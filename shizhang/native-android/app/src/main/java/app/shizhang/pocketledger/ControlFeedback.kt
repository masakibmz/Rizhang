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
import kotlinx.coroutines.launch

// One small draw-only highlight shared by click and combinedClick. No Material ripple.
internal data object LedgerPress : IndicationNodeFactory {
    override fun create(interactionSource: InteractionSource) = PressNode(interactionSource)
}

internal class PressNode(private val source: InteractionSource) :
    Modifier.Node(), DrawModifierNode {
    private var active = false

    override fun onAttach() {
        coroutineScope.launch {
            source.interactions.collect {
                when (it) {
                    is PressInteraction.Press -> active = true
                    is PressInteraction.Release,
                    is PressInteraction.Cancel -> active = false
                    else -> return@collect
                }
                invalidateDraw()
            }
        }
    }

    override fun onDetach() {
        active = false
    }

    override fun ContentDrawScope.draw() {
        drawContent()
        if (active) drawRect(Color.Gray.copy(alpha = .12f))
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
