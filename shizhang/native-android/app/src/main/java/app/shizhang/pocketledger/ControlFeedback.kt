package app.shizhang.pocketledger

import androidx.compose.animation.core.*
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.*
import androidx.compose.foundation.interaction.*
import androidx.compose.foundation.layout.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.ContentDrawScope
import androidx.compose.ui.graphics.drawscope.rotate
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.node.DrawModifierNode
import androidx.compose.ui.node.invalidateDraw
import androidx.compose.ui.semantics.*
import androidx.compose.ui.unit.dp
import androidx.compose.ui.graphics.drawscope.scale
import androidx.compose.ui.geometry.Rect
import kotlinx.coroutines.Job
import kotlinx.coroutines.launch

enum class PressStyle { Row, Key, Glass }

internal data class PressPose(val overlay: Float = 0f, val scale: Float = 1f, val alpha: Float = 1f)

internal fun PressStyle.pose(down: Boolean, dark: Boolean, full: Boolean): PressPose = when {
    !down -> PressPose()
    this == PressStyle.Row -> PressPose(overlay = if (dark) .070f else .045f)
    // Kit.h uses the key fallback when native UIGlass is unavailable.
    else -> PressPose(scale = if (full) .975f else 1f, alpha = .88f)
}

internal val PressStyle.releaseMs get() = if (this == PressStyle.Row) Motion.fade else Motion.focus

internal data class LedgerPress(val dark: Boolean, val level: Movement, val style: PressStyle = PressStyle.Row) :
    IndicationNodeFactory {
    override fun create(interactionSource: InteractionSource): Modifier.Node = FeedbackNode(interactionSource, this)
}

// The surface owns clipping. Drawing inside it also preserves the enclosing card's
// first/last corners without rounding interior seams or clipping its outer shadow.
private class FeedbackNode(private val source: InteractionSource, private val feedback: LedgerPress) :
    Modifier.Node(), DrawModifierNode {
    private var amount = 0f
    private var release: Job? = null
    private val pose = feedback.style.pose(true, feedback.dark, feedback.level.full)
    private val wash = if (feedback.dark) Color.White else Color.Black
    private val paint = Paint()

    override fun onAttach() {
        coroutineScope.launch {
            val held = mutableSetOf<PressInteraction.Press>()
            source.interactions.collect { event ->
                when (event) {
                    is PressInteraction.Press -> held.add(event)
                    is PressInteraction.Release -> held.remove(event.press)
                    is PressInteraction.Cancel -> held.remove(event.press)
                    else -> return@collect
                }
                release?.cancel()
                if (held.isNotEmpty()) {
                    amount = 1f
                    invalidateDraw()
                } else {
                    release = coroutineScope.launch {
                        animate(amount, 0f, animationSpec = feedback.level.spec(feedback.style.releaseMs)) { v, _ ->
                            amount = fraction(v)
                            invalidateDraw()
                        }
                    }
                }
            }
        }
    }

    override fun onDetach() {
        release?.cancel()
        amount = 0f
    }

    override fun ContentDrawScope.draw() {
        val p = amount
        if (p == 0f || feedback.style == PressStyle.Row) {
            drawContent()
            if (p != 0f) drawRect(wash, alpha = p * pose.overlay)
        } else {
            paint.alpha = mix(1f, pose.alpha, p)
            val canvas = drawContext.canvas
            canvas.saveLayer(Rect(Offset.Zero, size), paint)
            try {
                scale(mix(1f, pose.scale, p)) { this@draw.drawContent() }
            } finally {
                canvas.restore()
            }
        }
    }
}

@Composable
fun BusyMark(modifier: Modifier) {
    val tint = pal.tint
    val transition = rememberInfiniteTransition(label = "加载")
    val phase by
        transition.animateFloat(
            0f,
            12f,
            infiniteRepeatable(tween(900, easing = LinearEasing)),
            label = "进度",
        )
    Canvas(
        modifier.semantics {
            contentDescription = "正在处理"
            progressBarRangeInfo = ProgressBarRangeInfo.Indeterminate
        }
    ) {
        val r = size.minDimension / 2f
        repeat(12) { i ->
            rotate((i + phase.toInt()) * 30f) {
                drawLine(
                    tint.copy(alpha = .18f + i * .072f),
                    center - Offset(0f, r * .53f),
                    center - Offset(0f, r * .87f),
                    r * .16f,
                    StrokeCap.Round,
                )
            }
        }
    }
}

internal fun volumeAt(x: Float, width: Float, inset: Float): Float =
    (((x - inset) / (width - inset * 2).coerceAtLeast(1f)) * 100f).coerceIn(0f, 100f)

@Composable
fun VolumeTrack(
    value: Float,
    onValue: (Float) -> Unit,
    modifier: Modifier,
    onCommit: (Float) -> Unit,
    label: String = "操作音效音量",
) {
    val tint = pal.tint
    val track = pal.muted.copy(alpha = .22f)
    val current by rememberUpdatedState(value)
    val change by rememberUpdatedState(onValue)
    val save by rememberUpdatedState(onCommit)
    fun commit(next: Float) {
        change(next)
        save(next)
    }
    Canvas(
        modifier
            .reserveReturn()
            .height(44.dp)
            .semantics {
                contentDescription = label
                progressBarRangeInfo = ProgressBarRangeInfo(current, 0f..100f)
                setProgress {
                    commit(it.coerceIn(0f, 100f))
                    true
                }
            }
            .pointerInput(Unit) {
                detectTapGestures { commit(volumeAt(it.x, size.width.toFloat(), 14.dp.toPx())) }
            }
            .pointerInput(Unit) {
                var before = 0f
                var last = 0f
                detectHorizontalDragGestures(
                    onDragStart = {
                        before = current
                        last = current
                    },
                    onDragEnd = { save(last) },
                    onDragCancel = { change(before) },
                ) { pointer, _ ->
                    pointer.consume()
                    last = volumeAt(pointer.position.x, size.width.toFloat(), 14.dp.toPx())
                    change(last)
                }
            }
    ) {
        val pad = 14.dp.toPx()
        val end = size.width - pad
        val x = pad + (end - pad) * current / 100f
        val y = center.y
        drawLine(track, Offset(pad, y), Offset(end, y), 5.dp.toPx(), StrokeCap.Round)
        drawLine(tint, Offset(pad, y), Offset(x, y), 5.dp.toPx(), StrokeCap.Round)
        drawCircle(Color.Black.copy(.10f), pad, Offset(x, y + 1.dp.toPx()))
        drawCircle(Color.White, pad - 1.dp.toPx(), Offset(x, y))
    }
}
