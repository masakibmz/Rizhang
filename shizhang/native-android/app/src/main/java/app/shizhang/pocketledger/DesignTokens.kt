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

object Design {
    val action = 44.dp
    val form = 58.dp
    val stroke = .5.dp
    const val control = 14
    const val card = 22
    const val sheet = 28
}

// Continuous joins between the flat edges and the shoulders of a card.
data class ContinuousCorner(val radius: Int) : Shape {
    override fun createOutline(
        size: Size,
        layoutDirection: LayoutDirection,
        density: Density,
    ): Outline {
        val w = size.width
        val h = size.height
        val r = min(with(density) { radius.dp.toPx() } * 1.16f, min(w, h) * .5f)
        if (r <= 0f) return Outline.Rectangle(Rect(Offset.Zero, size))
        val k = r * .32f
        return Outline.Generic(
            Path().apply {
                moveTo(r, 0f)
                lineTo(w - r, 0f)
                cubicTo(w - k, 0f, w, k, w, r)
                lineTo(w, h - r)
                cubicTo(w, h - k, w - k, h, w - r, h)
                lineTo(r, h)
                cubicTo(k, h, 0f, h - k, 0f, h - r)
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
            tween(if (drag == null) motion.ms(Motion.tap) else 0),
            label = "开关",
        )
    Box(
        Modifier.size(51.dp, 31.dp)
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
