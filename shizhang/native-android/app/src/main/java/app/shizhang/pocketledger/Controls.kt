package app.shizhang.pocketledger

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
import androidx.compose.ui.platform.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.*
import androidx.compose.ui.text.style.*
import androidx.compose.ui.unit.*
import kotlin.math.*
import kotlinx.coroutines.*
import kotlinx.coroutines.flow.first

val LocalLedger = staticCompositionLocalOf<RzState> { error("No ledger") }
val LocalInk = compositionLocalOf<Palette> { error("No theme") }
val rz: RzState
    @Composable get() = LocalLedger.current
val pal: Palette
    @Composable get() = LocalInk.current
val bk: Book
    @Composable get() = rz.book

fun round(n: Int) = ContinuousCorner(n)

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
    weight: FontWeight = Bold,
) {
    AmountText(
        (if (hidden) "" else prefix) + money(cents, hidden),
        size,
        color,
        weight,
        modifier,
        align,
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
    val image = artwork("ui/$name.png", size)
    if (image != null)
        Image(image.image, description, image.fade(modifier.size(size.dp)), colorFilter = ColorFilter.tint(ink))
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
    val bitmap = artwork(asset?.let { "art/$it.png" }, size)
    val radius = round((size * .27).roundToInt())
    Box(
        modifier
            .size(size.dp)
            .clip(radius)
            .background(
                if (asset == null && name.isNotBlank())
                    rgb(accents[Math.floorMod(name.hashCode(), accents.size)])
                else if (bitmap == null) pal.soft
                else if (asset?.startsWith("bm") == true) Color.White else Color.Transparent
            ),
        contentAlignment = Alignment.Center,
    ) {
        if (bitmap != null)
            Image(bitmap.image, null, bitmap.fade(Modifier.fillMaxSize(if (asset!!.startsWith("bm")) .87f else 1f)))
        else if (asset != null) Box(Modifier.fillMaxSize())
        else if (name.isNotBlank())
            Glyph(
                when {
                    name.contains("车") -> "ArrowRightLeft"
                    name.contains("餐") -> "Utensils"
                    name.contains("费") -> "ReceiptText"
                    name.contains("卡") -> "CreditCard"
                    else -> "Tag"
                },
                (size * .56f).roundToInt(),
                Color.White,
            )
        else Glyph("Wallet", (size * .56).toInt(), pal.tint)
    }
}

@Composable
fun Modifier.hit(
    label: String? = null,
    enabled: Boolean = true,
    vibrate: Boolean = true,
    pulse: Pulse = Pulse.Select,
    style: PressStyle = if (pulse == Pulse.Key) PressStyle.Key else PressStyle.Row,
    click: () -> Unit,
): Modifier {
    val view = LocalView.current
    return this.clickable(
        interactionSource = null,
        indication = LedgerPress(pal.dark, motion, style),
        enabled = enabled,
        onClickLabel = label,
        role = Role.Button,
    ) {
        if (vibrate) view.pulse(pulse)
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
        modifier
            .size(Design.action)
            .clip(CircleShape)
            .hit(label, pulse = Pulse.Light, style = PressStyle.Key, click = click)
            .background(fill),
        contentAlignment = Alignment.Center,
    ) {
        Glyph(name, size, ink, description = label)
    }
}

@Composable
fun CardBox(
    modifier: Modifier = Modifier,
    fill: Color = pal.paper,
    radius: Int = Design.card,
    label: String? = null,
    onClick: (() -> Unit)? = null,
    content: @Composable ColumnScope.() -> Unit,
) {
    Column(
        modifier
            .fillMaxWidth()
            .then(if (fill == pal.paper && radius >= Design.card) Modifier.surfaceShadow(radius, CardShadow, pal) else Modifier)
            .clip(round(radius))
            .then(if (onClick == null) Modifier else Modifier.hit(label, click = onClick))
            .background(fill)
            .border(Design.stroke, pal.border, round(radius)),
        content = content,
    )
}

@Composable
fun Line(inset: Int = 16) {
    Box(
        Modifier.fillMaxWidth().padding(start = inset.dp, end = 12.dp).height(Design.stroke).background(pal.line)
    )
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
        T(title, Design.section, pal.ink, Bold, Modifier.weight(1f))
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
fun MoneyOption(title: String, value: String, icon: String = "", click: (() -> Unit)? = null) =
    Option(title, value, icon, monetary = true, click = click)

@Composable
fun Option(
    title: String,
    value: String = "",
    icon: String = "",
    tint: Color = pal.ink,
    selected: Boolean = false,
    monetary: Boolean = false,
    click: (() -> Unit)? = null,
) {
    Row(
        Modifier.fillMaxWidth()
            .then(if (click != null) Modifier.hit { click() } else Modifier)
            .heightIn(min = Design.form)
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
        if (monetary) {
            Space(6)
            AmountText(value, 15, pal.muted, Medium, Modifier.weight(1.65f), TextAlign.End)
        } else if (value.isNotEmpty())
            T(value, 14, pal.muted, modifier = Modifier.weight(1.2f), align = TextAlign.End)
        if (selected) {
            Space(6)
            Glyph("Check", 19, pal.tint)
        } else if (click != null) {
            Space(6)
            Glyph("ChevronRight", 13, pal.muted)
        }
    }
}

@Composable
fun Toggle(title: String, checked: Boolean, subtitle: String = "", onChange: (Boolean) -> Unit) {
    Row(
        Modifier.fillMaxWidth()
            .semantics {
                role = Role.Switch
                stateDescription = if (checked) "已开" else "已关"
            }
            .hit { onChange(!checked) }
            .heightIn(min = Design.form)
            .padding(horizontal = 16.dp, vertical = 5.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Column(Modifier.weight(1f)) {
            T(title, 16, pal.ink, Medium)
            if (subtitle.isNotEmpty()) T(subtitle, 12, pal.muted, lines = 3)
        }
        Space()
        SwitchTrack(checked, onChange)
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
            .heightIn(min = Design.form)
            .clip(round(Design.control))
            .hit(title, enabled, style = PressStyle.Key, click = click)
            .background(
                if (secondary) color.copy(alpha = .10f)
                else color.copy(alpha = if (enabled) 1f else .4f)
            )
            .padding(horizontal = 8.dp, vertical = 12.dp),
        contentAlignment = Alignment.Center,
    ) {
        FitLabel(title, 16, if (secondary) color else if (danger) Color.White else pal.onTint, Semi)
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
    val x by animateFloatAsState(selected.toFloat(), motion.spec(Motion.focus), label = "选择")
    BoxWithConstraints(
        modifier
            .reserveReturn()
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
                    Modifier.weight(1f).fillMaxHeight().clip(round(10)).hit(name, style = PressStyle.Glass) { set(index) },
                    contentAlignment = Alignment.Center,
                ) {
                    if (icons) Glyph(name, 16, pal.ink, description = when (name) {
                        "ChartPie" -> "环图"
                        "ChartColumn" -> "柱状图"
                        else -> name
                    })
                    else
                        FitLabel(
                            name,
                            14,
                            if (index == selected) pal.ink else pal.muted,
                            if (index == selected) Semi else Medium,
                            Modifier.padding(horizontal = 3.dp),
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
            T(action, 15, pal.tint, Semi, Modifier.clip(round(14)).hit(style = PressStyle.Key) { click() }.padding(12.dp))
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
            .heightIn(min = Design.form)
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
            Modifier.weight(1f).reserveReturn().focusRequester(request).padding(vertical = 10.dp),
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
    if (autofocus) {
        val page = LocalRoute.current
        val state = rz
        LaunchedEffect(page) {
            snapshotFlow { page.progress >= 1f || page.closing }.first { it }
            if (!page.closing && state.stack.lastOrNull() === page) request.requestFocus()
        }
    }
}
