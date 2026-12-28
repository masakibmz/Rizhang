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
import androidx.compose.ui.input.pointer.util.VelocityTracker
import androidx.compose.ui.layout.*
import androidx.compose.ui.platform.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.unit.*
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*

internal fun shouldDismiss(
    progress: Float,
    velocity: Float,
    length: Float,
    side: Boolean,
): Boolean {
    val distance = (1 - progress) * length
    if (velocity < -360f) return false
    return if (side) distance > max(64f, length * .22f) || distance > 18f && velocity > 680f
    else progress < .62f || distance > 20f && velocity > 630f
}

@Composable
internal fun DriveSheet(s: RzState, page: Route, level: Movement) {
    LaunchedEffect(page.closing, page.tracking, level) {
        if (page.tracking) return@LaunchedEffect
        val from = page.progress
        val end = if (page.closing) 0f else 1f
        val travel = abs(end - from)
        val speed = page.releaseSpeed * (if (page.closing) 1 else -1)
        val seconds =
            if (page.deletedBill != null) .20f
            else if (s.arrival?.page === page && page.closing) CardFlight * .52f
            else if (page.item is WalletFlight) max(.105f, travel * if (page.closing) .59f else .72f)
            else if (page.name == "detail") max(.155f, travel * if (page.closing) .42f else .5f)
            else if (speed > 0f) min(.135f + .18f * travel, max(.11f, 2.7f * travel / speed))
            else .135f + .18f * travel
        val slope = if (speed > 0f) (speed * seconds / max(.001f, travel)).coerceAtMost(3f) else 0f
        if (travel > .0001f)
            frames(level.ms((seconds * 1000).roundToInt())) { t ->
                val f =
                    if (page.item is WalletFlight) t
                    else if (page.name == "detail" && page.side == 0f)
                        1 - (1 - t).pow(3) * (1 + 2.15f * t)
                    else glideAt(t, slope)
                page.progress = mix(from, end, f)
            }
        page.progress = end
        if (end == 0f) s.sheets.finish(page)
        else {
            page.reversible = false
            page.side = 0f
            page.releaseSpeed = 0f
        }
    }
    DisposableEffect(page) { onDispose { page.tracking = false } }
}

// Children get first refusal on scroll, slider, photo zoom and row action gestures.
internal fun Modifier.returnGesture(page: Route, s: RzState, level: Movement) =
    pointerInput(page, level) {
        try {
            awaitEachGesture {
                val start = awaitFirstDown(false)
                if (s.sheets.layers.lastOrNull() !== page || page.closing || page.zoomed || s.busy)
                    return@awaitEachGesture
                val velocity = VelocityTracker()
                velocity.addPosition(start.uptimeMillis, start.position)
                var engaged = false
                var side = 0f
                var initial = 1f
                var cancelled = false
                var length = 1f
                while (true) {
                    val event = awaitPointerEvent()
                    val point = event.changes.firstOrNull { it.id == start.id }
                    if (point == null || event.changes.size > 1 || page.closing || s.busy) {
                        cancelled = true
                        break
                    }
                    velocity.addPosition(point.uptimeMillis, point.position)
                    if (!point.pressed) break
                    val delta = point.position - start.position
                    if (!engaged) {
                        if (point.isConsumed) return@awaitEachGesture
                        if (
                            page.item is CategoryPick &&
                                page.item.parent.isNotBlank() &&
                                start.position.y < 65.dp.toPx() &&
                                kotlin.math.abs(delta.y) > 32.dp.toPx() &&
                                (delta.y < 0) != page.expanded
                        ) {
                            point.consume()
                            page.expanded = delta.y < 0f
                            return@awaitEachGesture
                        }
                        if (delta.getDistance() < viewConfiguration.touchSlop) continue
                        side =
                            when {
                                abs(delta.x) > 1.35f * abs(delta.y) -> sign(delta.x)
                                delta.y > abs(delta.x) -> 0f
                                else -> return@awaitEachGesture
                            }
                        if (page.progress < 1f && page.side != side) return@awaitEachGesture
                        page.reversible = true
                        page.tracking = true
                        page.side = side
                        initial = page.progress
                        length =
                            (if (side == 0f) size.height else size.width).coerceAtLeast(1).toFloat()
                        if (page.item is WalletFlight && side == 0f)
                            length = min(310.dp.toPx(), size.width * .70f)
                        engaged = true
                    }
                    point.consume()
                    page.progress =
                        fraction(initial - (if (side == 0f) delta.y else delta.x * side) / length)
                }
                if (engaged) {
                    val v = velocity.calculateVelocity()
                    val speed = if (side == 0f) v.y else v.x * side
                    page.releaseSpeed = speed / length
                    val close =
                        !cancelled &&
                            if (page.item is WalletFlight && side == 0f) {
                                speed / density >= -390 &&
                                    (page.progress < .68f ||
                                        page.progress < .95f && speed / density > 560)
                            } else
                                shouldDismiss(
                                    page.progress,
                                    speed / density,
                                    length / density,
                                    side != 0f,
                                )
                    if (close && s.stack.lastOrNull() === page) s.pop()
                    page.tracking = false
                }
            }
        } finally {
            page.tracking = false
        }
    }
