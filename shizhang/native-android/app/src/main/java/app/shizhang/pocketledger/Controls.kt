package app.shizhang.pocketledger

import android.app.DatePickerDialog
import android.app.TimePickerDialog
import android.content.Context
import androidx.compose.animation.*
import androidx.compose.animation.core.*
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.shape.*
import androidx.compose.foundation.text.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.*
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.platform.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.*
import androidx.compose.ui.text.style.*
import androidx.compose.ui.unit.*
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*

val accents = listOf(0x1c50cf, 0x7040c5, 0xad306b, 0xb93038, 0x984403, 0x0f7048, 0x006c79, 0x434755)
val nights = listOf(0x98b9ff, 0xc0a5ff, 0xff9bc4, 0xff9895, 0xffbd7a, 0x70e0b8, 0x78dee5, 0xc2c8d4)

fun rgb(rgb: Int) = Color(0xff000000.toInt() or rgb)

class Palette(val dark: Boolean, b: Book) {
    private fun c(day: Int, night: Int) = rgb(if (dark) night else day)

    val ink = c(0x182033, 0xeff3fa)
    val muted = c(0x566176, 0xb4c1d4)
    val paper = c(0xffffff, 0x202735)
    val sheet = c(0xeff2f7, 0x161c26)
    val floating = c(0xffffff, 0x272f3e)
    val receipt = c(0xfffef9, 0x242b38)
    val line = c(0x33425b, 0xd1dcf0).copy(if (dark) .14f else .115f)
    val tint =
        b.raw.optInt("tint").let { i ->
            if (i == 8)
                Color.hsv(
                    b.raw.optInt("hue").coerceIn(0, 360).toFloat(),
                    if (dark) .32f else .81f,
                    if (dark) 1f else .72f,
                )
            else rgb((if (dark) nights else accents).getOrElse(i) { accents.first() })
        }
    val onTint = if (dark) rgb(0x11151d) else Color.White
    val bg = lerp(c(0xf5f7fb, 0x11151d), tint, if (dark) .018f else .026f)
    val soft = lerp(paper, tint, if (dark) .17f else .09f)
    private val good = c(0x056845, 0x60dfb1)
    private val bad = c(0xb92d40, 0xff929a)
    val red = bad
    val income = if (b.raw.flag("greenOut")) bad else good
    val expense = if (b.raw.flag("greenOut")) good else bad

    fun bill(r: Bill) =
        when {
            r.move -> ink
            r.credit -> income
            else -> expense
        }
}

val LocalLedger = staticCompositionLocalOf<RzState> { error("No ledger") }
val LocalInk = compositionLocalOf<Palette> { error("No theme") }
val rz: RzState
    @Composable get() = LocalLedger.current
val pal: Palette
    @Composable get() = LocalInk.current
val bk: Book
    @Composable get() = rz.book

fun round(n: Int) = RoundedCornerShape(n.dp)

val Medium = FontWeight.Medium
val Semi = FontWeight.SemiBold
val Bold = FontWeight.Bold
val Heavy = FontWeight.ExtraBold

@Composable
fun T(
    text: String,
    size: Int = 16,
    color: Color = pal.ink,
    weight: FontWeight = FontWeight.Normal,
    modifier: Modifier = Modifier,
    align: TextAlign? = null,
    lines: Int = 1,
) {
    Text(
        text,
        modifier,
        color,
        size.sp,
        fontWeight = weight,
        textAlign = align,
        maxLines = lines,
        overflow = TextOverflow.Ellipsis,
        lineHeight = (size * 1.31).sp,
        style = TextStyle(fontFeatureSettings = "tnum"),
    )
}

@Composable
fun Amount(
    cents: Long,
    size: Int = 18,
    color: Color = pal.ink,
    modifier: Modifier = Modifier,
    align: TextAlign? = null,
    hidden: Boolean = bk.hidden,
    prefix: String = "",
) {
    val text = (if (hidden) "" else prefix) + money(cents, hidden)
    var scale by remember(text, size) { mutableFloatStateOf(1f) }
    Text(
        text,
        modifier,
        color,
        (size * scale).sp,
        fontWeight = Bold,
        textAlign = align,
        maxLines = 1,
        softWrap = false,
        overflow = TextOverflow.Ellipsis,
        style = TextStyle(fontFeatureSettings = "tnum", letterSpacing = (-.28).sp),
        onTextLayout = { if (it.didOverflowWidth && scale > .62f) scale -= .06f },
    )
}

@Composable
fun Glyph(
    name: String,
    size: Int = 22,
    ink: Color = pal.ink,
    modifier: Modifier = Modifier,
    description: String? = null,
) {
    val art = rz.art
    val image = remember(name) { art.load("ui/$name.png")?.asImageBitmap() }
    if (image != null)
        Image(image, description, modifier.size(size.dp), colorFilter = ColorFilter.tint(ink))
    else Box(modifier.size(size.dp))
}

fun standard(v: String) =
    when (v) {
        "三餐" -> "餐饮"
        "饮料" -> "饮品"
        "住房" -> "居家"
        "电器数码" -> "数码"
        "其它" -> "其他"
        "微信支付" -> "微信"
        "付费会员" -> "会员订阅"
        "招行" -> "招商银行"
        "建行" -> "建设银行"
        else -> v
    }

@Composable
fun Tile(name: String, size: Int = 39, fallback: String = "", modifier: Modifier = Modifier) {
    val s = rz
    val asset =
        remember(s.library, name, fallback) {
            val lib = s.library
            listOf(name, standard(name), fallback, standard(fallback)).firstNotNullOfOrNull { n ->
                lib.dict("logos")
                    .str(n)
                    .ifEmpty { lib.dict("tiles").str(n) }
                    .takeIf { it.isNotEmpty() }
            }
        }
    val bitmap = remember(asset) { asset?.let { s.art.load("art/$it.png")?.asImageBitmap() } }
    val radius = round((size * .285).roundToInt())
    Box(
        modifier
            .size(size.dp)
            .clip(radius)
            .background(
                if (asset == null) pal.soft
                else if (asset.startsWith("bm")) Color.White else Color.Transparent
            ),
        contentAlignment = Alignment.Center,
    ) {
        if (bitmap != null)
            Image(bitmap, null, Modifier.fillMaxSize(if (asset!!.startsWith("bm")) .87f else 1f))
        else if (name.isNotBlank()) T(name.take(1), (size * .46).toInt(), pal.tint, Bold)
        else Glyph("Wallet", (size * .56).toInt(), pal.tint)
    }
}

@Composable
fun Modifier.hit(
    label: String? = null,
    enabled: Boolean = true,
    vibrate: Boolean = true,
    click: () -> Unit,
): Modifier {
    val haptic = LocalHapticFeedback.current
    return this.clickable(enabled = enabled, onClickLabel = label, role = Role.Button) {
        if (vibrate) haptic.performHapticFeedback(HapticFeedbackType.TextHandleMove)
        click()
    }
}

@Composable
fun IconTap(
    name: String,
    label: String,
    modifier: Modifier = Modifier,
    ink: Color = pal.ink,
    size: Int = 22,
    fill: Color = Color.Transparent,
    click: () -> Unit,
) {
    Box(
        modifier.size(44.dp).clip(CircleShape).background(fill).hit(label, click = click),
        contentAlignment = Alignment.Center,
    ) {
        Glyph(name, size, ink, description = label)
    }
}

@Composable
fun CardBox(
    modifier: Modifier = Modifier,
    fill: Color = pal.paper,
    radius: Int = 22,
    content: @Composable ColumnScope.() -> Unit,
) {
    Column(
        modifier
            .fillMaxWidth()
            .clip(round(radius))
            .background(fill)
            .border(.6.dp, pal.line, round(radius)),
        content = content,
    )
}

@Composable
fun Line(inset: Int = 16) {
    Box(Modifier.fillMaxWidth().padding(start = inset.dp).height(.6.dp).background(pal.line))
}

@Composable
fun Gap(size: Int = 12) {
    Spacer(Modifier.height(size.dp))
}

@Composable
fun Space(size: Int = 8) {
    Spacer(Modifier.width(size.dp))
}

@Composable
fun Section(title: String, detail: String = "", action: (() -> Unit)? = null) {
    Row(
        Modifier.fillMaxWidth().heightIn(min = 44.dp).padding(horizontal = 4.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        T(title, 18, pal.ink, Bold, Modifier.weight(1f))
        if (detail.isNotEmpty())
            T(
                detail,
                14,
                if (action != null) pal.tint else pal.muted,
                Medium,
                if (action != null) Modifier.clip(round(10)).hit { action() }.padding(10.dp)
                else Modifier,
            )
    }
}

@Composable
fun Hint(text: String) {
    T(
        text,
        13,
        pal.muted,
        modifier = Modifier.fillMaxWidth().padding(horizontal = 5.dp, vertical = 7.dp),
        lines = 10,
    )
}

@Composable
fun Option(
    title: String,
    value: String = "",
    icon: String = "",
    tint: Color = pal.ink,
    selected: Boolean = false,
    click: (() -> Unit)? = null,
) {
    Row(
        Modifier.fillMaxWidth()
            .then(if (click != null) Modifier.hit { click() } else Modifier)
            .heightIn(min = 56.dp)
            .padding(horizontal = 16.dp, vertical = 6.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        if (icon.isNotEmpty()) {
            Box(
                Modifier.size(32.dp).clip(round(10)).background(pal.soft),
                contentAlignment = Alignment.Center,
            ) {
                Glyph(icon, 18, pal.tint)
            }
            Space(11)
        }
        T(title, 16, tint, Medium, Modifier.weight(1f))
        if (value.isNotEmpty())
            T(value, 14, pal.muted, modifier = Modifier.weight(1.2f), align = TextAlign.End)
        if (selected) {
            Space(6)
            Glyph("Check", 19, pal.tint)
        } else if (click != null) {
            Space(6)
            Glyph("ChevronRight", 16, pal.muted.copy(alpha = .78f))
        }
    }
}

@Composable
fun Toggle(title: String, checked: Boolean, subtitle: String = "", onChange: (Boolean) -> Unit) {
    Row(
        Modifier.fillMaxWidth()
            .hit { onChange(!checked) }
            .heightIn(min = 56.dp)
            .padding(horizontal = 16.dp, vertical = 5.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Column(Modifier.weight(1f)) {
            T(title, 16, pal.ink, Medium)
            if (subtitle.isNotEmpty()) T(subtitle, 12, pal.muted, lines = 3)
        }
        Space()
        val progress by animateFloatAsState(if (checked) 1f else 0f, label = "开关")
        Box(
            Modifier.semantics { stateDescription = if (checked) "已开" else "已关" }
                .size(50.dp, 30.dp)
                .clip(CircleShape)
                .background(lerp(pal.muted.copy(alpha = .22f), pal.tint, progress))
        ) {
            Box(
                Modifier.offset { IntOffset((2 + progress * 20).dp.roundToPx(), 2.dp.roundToPx()) }
                    .size(26.dp)
                    .shadow(2.dp, CircleShape)
                    .background(Color.White, CircleShape)
            )
        }
    }
}

@Composable
fun CTA(
    title: String,
    modifier: Modifier = Modifier,
    danger: Boolean = false,
    secondary: Boolean = false,
    enabled: Boolean = true,
    click: () -> Unit,
) {
    val color = if (danger) pal.red else pal.tint
    Box(
        modifier
            .fillMaxWidth()
            .heightIn(min = 50.dp)
            .clip(round(16))
            .background(
                if (secondary) color.copy(alpha = .10f)
                else color.copy(alpha = if (enabled) 1f else .4f)
            )
            .hit(title, enabled, click = click)
            .padding(horizontal = 8.dp, vertical = 12.dp),
        contentAlignment = Alignment.Center,
    ) {
        T(title, 16, if (secondary) color else if (danger) Color.White else pal.onTint, Semi)
    }
}

@Composable
fun Segments(
    labels: List<String>,
    selected: Int,
    modifier: Modifier = Modifier,
    icons: Boolean = false,
    set: (Int) -> Unit,
) {
    val theme = pal
    val x by animateFloatAsState(selected.toFloat(), spring(stiffness = 600f), label = "选择")
    BoxWithConstraints(
        modifier
            .height(36.dp)
            .clip(round(14))
            .background(pal.muted.copy(alpha = .12f))
            .padding(3.dp)
    ) {
        val cell = maxWidth / labels.size
        Box(
            Modifier.offset { IntOffset((cell * x).roundToPx(), 0) }
                .width(cell)
                .fillMaxHeight()
                .shadow(2.dp, round(11))
                .background(theme.floating, round(11))
        )
        Row(Modifier.fillMaxSize()) {
            labels.forEachIndexed { index, name ->
                Box(
                    Modifier.weight(1f).fillMaxHeight().clip(round(10)).hit(name) { set(index) },
                    contentAlignment = Alignment.Center,
                ) {
                    if (icons) Glyph(name, 17, if (index == selected) pal.tint else pal.muted)
                    else
                        T(
                            name,
                            14,
                            if (index == selected) pal.ink else pal.muted,
                            if (index == selected) Semi else Medium,
                        )
                }
            }
        }
    }
}

@Composable
fun Placeholder(
    title: String,
    info: String = "",
    icon: String = "ReceiptText",
    action: String = "",
    click: (() -> Unit)? = null,
) {
    Column(
        Modifier.fillMaxWidth().padding(horizontal = 12.dp, vertical = 20.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Glyph(icon, 36, pal.muted.copy(alpha = .66f))
        Gap(10)
        T(title, 17, pal.ink, Semi)
        if (info.isNotBlank()) {
            Gap(4)
            T(info, 14, pal.muted, align = TextAlign.Center, lines = 3)
        }
        if (click != null) {
            Gap(9)
            T(action, 15, pal.tint, Semi, Modifier.clip(round(14)).hit { click() }.padding(12.dp))
        }
    }
}

@Composable
fun Field(
    value: String,
    hint: String,
    modifier: Modifier = Modifier,
    number: Boolean = false,
    autofocus: Boolean = false,
    icon: String = "",
    action: (() -> Unit)? = null,
    change: (String) -> Unit,
) {
    val request = remember { FocusRequester() }
    val keyboard = LocalSoftwareKeyboardController.current
    Row(
        modifier
            .fillMaxWidth()
            .heightIn(min = 47.dp)
            .background(pal.muted.copy(alpha = .083f), round(14))
            .padding(horizontal = 13.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        if (icon.isNotBlank()) {
            Glyph(icon, 18, pal.muted)
            Space()
        }
        BasicTextField(
            value,
            { if (it.length <= 1000) change(it) },
            Modifier.weight(1f).focusRequester(request).padding(vertical = 10.dp),
            textStyle = TextStyle(color = pal.ink, fontSize = 16.sp),
            cursorBrush = SolidColor(pal.tint),
            singleLine = true,
            keyboardOptions =
                KeyboardOptions(
                    keyboardType = if (number) KeyboardType.Decimal else KeyboardType.Text,
                    imeAction = ImeAction.Done,
                ),
            keyboardActions =
                KeyboardActions(
                    onDone = {
                        keyboard?.hide()
                        action?.invoke()
                    }
                ),
            decorationBox = { inner ->
                Box {
                    if (value.isBlank()) T(hint, 16, pal.muted.copy(alpha = .72f))
                    inner()
                }
            },
        )
        if (value.isNotEmpty()) Glyph("CircleX", 18, pal.muted, Modifier.hit("清空") { change("") })
    }
    if (autofocus)
        LaunchedEffect(Unit) {
            delay(120)
            request.requestFocus()
        }
}

fun chooseDay(context: Context, date: LocalDate, done: (LocalDate) -> Unit) {
    DatePickerDialog(
            context,
            { _, year, month, day -> done(LocalDate.of(year, month + 1, day)) },
            date.year,
            date.monthValue - 1,
            date.dayOfMonth,
        )
        .show()
}

fun chooseTime(context: Context, time: LocalTime, done: (LocalTime) -> Unit) {
    TimePickerDialog(
            context,
            { _, hour, minute -> done(LocalTime.of(hour, minute)) },
            time.hour,
            time.minute,
            true,
        )
        .show()
}
