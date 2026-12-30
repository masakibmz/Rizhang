package app.shizhang.pocketledger

import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.input.pointer.*
import androidx.compose.ui.input.pointer.util.VelocityTracker
import androidx.compose.foundation.gestures.*
import kotlin.math.abs

/**
 * Keep a departing route on screen until its own last rendered frame. Logical navigation changes
 * immediately, so chained choices return to the correct draft.
 */
class SheetStack {
    private val retained = mutableStateListOf<Route>()
    val layers: List<Route>
        get() = retained

    val active by derivedStateOf { retained.filterNot { it.closing } }
    val coverage
        get() = retained.maxOfOrNull { it.progress } ?: 0f

    val inTransition
        get() =
            retained.any { it.closing || it.progress < 1f && !it.tracking }

    fun push(route: Route) {
        retained.add(route)
    }

    fun pop() {
        active.lastOrNull()?.let {
            it.reversible = it.tracking || it.pushed || it.item is WalletFlight || it.item is RecordSource
            it.closing = true
        }
    }

    fun closeAll() {
        retained.forEach {
            it.reversible = false
            it.closing = true
        }
    }

    fun finish(route: Route) {
        if (route.closing) retained.remove(route)
    }

    // A route from a different book must never be rebound to the new book.
    fun reset() = retained.clear()
}

internal inline fun Route?.duringTakeover(handle: () -> Unit) {
    try {
        if (this != null) beginTracking(horizontal || pushed && item !is WalletFlight)
        handle()
    } finally {
        this?.endTracking()
    }
}

// A gesture belongs to the surface where it began. Never deliver an up-event to
// a replacement sheet, even if a write or navigation finished between events.
internal fun Modifier.routeTouches(s: RzState) =
    pointerInput(s, s.foreground) {
        awaitEachGesture {
            val down = awaitFirstDown(false, PointerEventPass.Initial)
            val owner = s.navigation.top
            val outside = owner != null && (!owner.pushed || owner.host != null) &&
                down.position.y < (owner.host ?: owner).topY
            var blocked = s.busy || owner?.tracking == true || s.navigation.transitioning
            val caught = owner?.takeIf {
                !s.busy && !outside && !it.tracking && it.progress > 0f && it.progress < 1f &&
                    (it.reversible || !it.closing && (it.item is WalletFlight || it.item is RecordSource))
            }
            val from = caught?.progress ?: 0f
            val wasClosing = caught?.closing == true
            val tracker = caught?.let { VelocityTracker() }
            var moved = false
            if (blocked || outside) down.consume()
            caught.duringTakeover {
                if (caught != null) {
                    tracker?.addPosition(down.uptimeMillis, down.position)
                    blocked = true
                }
                while (true) {
                    val changes = awaitPointerEvent(PointerEventPass.Initial).changes
                    if (owner !== s.navigation.top || s.busy || changes.size > 1) blocked = true
                    if (blocked || outside) changes.forEach { it.consume() }
                    val point = changes.singleOrNull() ?: break
                    if (owner !== s.navigation.top || s.busy || point.id != down.id) break
                    if (caught != null && tracker != null) {
                        tracker.addPosition(point.uptimeMillis, point.position)
                        val delta = point.position - down.position
                        val travel = if (caught.horizontal) delta.x else delta.y
                        val span = when {
                            caught.horizontal -> size.width.toFloat()
                            caught.item is WalletFlight -> minOf(310f * density, size.width * .7f)
                            else -> caught.panelHeight
                        }.coerceAtLeast(1f)
                        if (abs(travel) > viewConfiguration.touchSlop) moved = true
                        if (moved) caught.progress = fraction(from - travel / span)
                        if (!point.pressed) {
                            val v = tracker.calculateVelocity()
                            val close = when {
                                moved -> caught.release(if (caught.horizontal) v.x else v.y, span, density)
                                caught.item is WalletFlight && !caught.horizontal -> !wasClosing
                                else -> wasClosing
                            }
                            // A tap keeps the sampled glide velocity, including its sign.
                            if (close) s.pop()
                        }
                    }
                    if (!point.pressed) {
                        if (outside && !blocked && owner?.pushed == false && point.position.y < owner.topY) s.pop()
                        break
                    }
                }
            }
        }
    }
