package app.shizhang.pocketledger

import androidx.compose.animation.*
import androidx.compose.animation.core.*
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.shape.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.*
import androidx.compose.ui.input.pointer.*
import androidx.compose.ui.layout.*
import androidx.compose.ui.platform.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.unit.*
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*

val accents = listOf(0x1c50cf, 0x7040c5, 0xad306b, 0xb93038, 0x984403, 0x0f7048, 0x006c79, 0x434755)
val nights = listOf(0x98b9ff, 0xc0a5ff, 0xff9bc4, 0xff9895, 0xffbd7a, 0x70e0b8, 0x78dee5, 0xc2c8d4)

fun rgb(rgb: Int) = Color(0xff000000.toInt() or rgb)

class Palette(val dark: Boolean, b: Book, elevated: Boolean = false) {
    private fun c(day: Int, night: Int) = rgb(if (dark) night else day)

    val ink = c(0x182033, 0xeff3fa)
    val muted = c(0x566176, 0xb4c1d4)
    val canvas = c(0xf4f5f8, 0x101216)
    val card = c(0xffffff, 0x1e2128)
    val sheet = c(0xf2f3f7, 0x15181e)
    val floating = c(0xffffff, 0x292d35)
    val paper = if (elevated) floating else card
    val inverse = c(0xffffff, 0xf5f8ff)
    val scrim = c(0x0f1729, 0x080d17)
    val functionKey = c(0xe0e6ef, 0x353f51)
    val receipt = c(0xfffef9, 0x242b38)
    val rule = c(0x33425b, 0xd1dcf0)
    val line = rule.copy(if (dark) .14f else .070f)
    val border = rule.copy(if (dark) .10f else .050f)
    val tint =
        b.raw.optInt("tint").let { i ->
            if (i == 8)
                Color.hsv(
                    b.raw.optInt("hue").coerceIn(0, 360).toFloat(),
                    if (dark) .32f else .81f,
                    if (dark) 1f else .43f,
                )
            else rgb((if (dark) nights else accents).getOrElse(i) { if (dark) nights.first() else accents.first() })
        }
    val onTint = if (dark) canvas else inverse
    // UIKit mixes the encoded RGB components directly. Compose lerp uses Oklab.
    private val mixRatio = if (dark) .012f else .010f
    val bg = Color(
        mix(canvas.red, tint.red, mixRatio),
        mix(canvas.green, tint.green, mixRatio),
        mix(canvas.blue, tint.blue, mixRatio),
    )
    val soft = tint.copy(if (dark) .17f else .09f)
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

object Design {
    val inset = 16.dp
    val header = 66.dp
    val navHeader = 61.dp
    val actionStep = 54.dp
    val record = 69.dp
    const val section = 19
    const val title = 25
    const val lead = 17
    const val body = 16
    const val caption = 13
    const val micro = 11
    val action = 44.dp
    val form = 52.dp
    val stroke = .5.dp
    const val control = 14
    const val card = 22
    const val sheet = 28
}

internal data class SurfaceShadow(val blur: Float, val dy: Float, val day: Float, val night: Float)
internal val CardShadow = SurfaceShadow(9f, 3f, .042f, .13f)
internal val OverlayShadow = SurfaceShadow(18f, 7f, .15f, .27f)
internal val KeyShadow = SurfaceShadow(1.6f, 1.2f, .085f, .20f)
internal val ReturnShadow = SurfaceShadow(18f, 0f, .14f, .28f)

// A nine-slice alpha mask avoids allocating a full bitmap for a long ledger or
// sheet. Only the straight edges stretch. Shadow and content clip are independent.
internal fun Modifier.surfaceShadow(radius: Int, spec: SurfaceShadow, palette: Palette): Modifier =
    drawWithCache {
        val blur = spec.blur.dp.toPx()
        val pad = ceil(blur * 2).toInt()
        val r = min(radius.dp.toPx(), size.minDimension * .5f)
        val edge = ceil(r).toInt() + 2 * pad
        val side = 2 * edge + 1
        val bitmap = android.graphics.Bitmap.createBitmap(side, side, android.graphics.Bitmap.Config.ALPHA_8)
        val paint = android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG).apply {
            maskFilter = android.graphics.BlurMaskFilter(blur, android.graphics.BlurMaskFilter.Blur.NORMAL)
        }
        val inset = pad.toFloat()
        android.graphics.Canvas(bitmap).drawRoundRect(inset, inset, side - inset, side - inset, r, r, paint)
        val image = bitmap.asImageBitmap()
        val filter = ColorFilter.tint(palette.scrim)
        val opacity = if (palette.dark) spec.night else spec.day
        val yOffset = spec.dy.dp.roundToPx()
        fun cuts(length: Int): IntArray {
            val end = min(edge, pad + length / 2)
            return intArrayOf(-pad, end - pad, length + pad - end, length + pad)
        }
        val x = cuts(size.width.roundToInt())
        val y = cuts(size.height.roundToInt())
        val src = intArrayOf(0, edge, edge + 1, side)
        onDrawBehind {
            for (j in 0..2) for (i in 0..2) {
                val w = x[i + 1] - x[i]
                val h = y[j + 1] - y[j]
                if (w == 0 || h == 0) continue
                drawImage(image, IntOffset(src[i], src[j]),
                    IntSize(src[i + 1] - src[i], src[j + 1] - src[j]),
                    IntOffset(x[i], y[j] + yOffset), IntSize(w, h), alpha = opacity, colorFilter = filter)
            }
        }
    }

// Continuous joins between the flat edges and the shoulders of a card.
data class ContinuousCorner(val radius: Float, val topOnly: Boolean = false) : Shape {
    constructor(radius: Int) : this(radius.toFloat())

    override fun createOutline(
        size: Size,
        layoutDirection: LayoutDirection,
        density: Density,
    ): Outline {
        val w = size.width
        val h = size.height
        val r = min(with(density) { radius.dp.toPx() }, min(w * .5f, if (topOnly) h else h * .5f))
        if (r <= 0f) return Outline.Rectangle(Rect(Offset.Zero, size))
        val k = r * .32f
        return Outline.Generic(
            Path().apply {
                moveTo(r, 0f)
                lineTo(w - r, 0f)
                cubicTo(w - k, 0f, w, k, w, r)
                if (topOnly) {
                    lineTo(w, h)
                    lineTo(0f, h)
                } else {
                    lineTo(w, h - r)
                    cubicTo(w, h - k, w - k, h, w - r, h)
                    lineTo(r, h)
                    cubicTo(k, h, 0f, h - k, 0f, h - r)
                }
                lineTo(0f, r)
                cubicTo(0f, k, k, 0f, r, 0f)
                close()
            }
        )
    }
}

@Composable
fun Modifier.glass(shape: Shape = CircleShape, depth: Int = 5): Modifier {
    val c = pal
    return shadow(
            depth.dp,
            shape,
            spotColor = Color.Black.copy(.17f),
            ambientColor = Color.Black.copy(.06f),
        )
        .clip(shape)
        .background(
            Brush.verticalGradient(
                listOf(
                    lerp(c.floating, Color.White, if (c.dark) .075f else .4f).copy(.96f),
                    lerp(c.floating, c.bg, .21f).copy(.92f),
                )
            )
        )
        .border(
            .7.dp,
            Brush.verticalGradient(listOf(Color.White.copy(if (c.dark) .27f else .97f), c.line)),
            shape,
        )
}

@Composable
fun SwitchTrack(checked: Boolean, change: (Boolean) -> Unit) {
    val view = LocalView.current
    var drag by remember(checked) { mutableStateOf<Float?>(null) }
    val target = if (checked) 1f else 0f
    val p by
        animateFloatAsState(
            drag ?: target,
            motion.spec(if (drag == null) Motion.tap else 0),
            label = "开关",
        )
    Box(
        Modifier.size(51.dp, 31.dp).reserveReturn()
            .clip(CircleShape)
            .background(lerp(pal.muted.copy(.23f), pal.tint, p))
            .pointerInput(checked) {
                detectHorizontalDragGestures(
                    onDragStart = { drag = target },
                    onDragCancel = { drag = null },
                    onDragEnd = {
                        val next = (drag ?: target) > .5f
                        drag = null
                        if (checked != next) {
                            view.pulse()
                            change(next)
                        }
                    },
                ) { event, dx ->
                    event.consume()
                    drag = fraction((drag ?: target) + dx / 20.dp.toPx())
                }
            }
    ) {
        Box(
            Modifier.offset { IntOffset((2 + p * 20).dp.roundToPx(), 2.dp.roundToPx()) }
                .size(27.dp)
                .shadow(3.dp, CircleShape)
                .background(Color.White, CircleShape)
        )
    }
}
