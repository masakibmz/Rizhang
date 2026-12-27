package app.shizhang.pocketledger

import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.input.pointer.*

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
            retained.any { it.closing || it.progress < 1f && !it.tracking && it.releaseSpeed == 0f }

    fun push(route: Route) {
        retained.add(route)
    }

    fun pop() {
        active.lastOrNull()?.let {
            it.reversible = it.tracking || it.item is WalletFlight || it.item is RecordSource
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

// A gesture belongs to the surface where it began. Never deliver an up-event to
// a replacement sheet, even if a write or navigation finished between events.
internal fun Modifier.routeTouches(s: RzState) =
    pointerInput(s) {
        awaitPointerEventScope {
            var owner: Route? = null
            var blocked = false
            var outside = false
            var down = false
            var caught: Route? = null
            var origin = androidx.compose.ui.geometry.Offset.Zero
            var from = 0f
            var moved = false
            var wasClosing = false
            while (true) {
                val changes = awaitPointerEvent(PointerEventPass.Initial).changes
                if (!down) {
                    if (changes.none { it.pressed }) continue
                    owner = s.stack.lastOrNull()
                    outside = owner?.let { changes.first().position.y < it.topY } == true
                    blocked = s.busy || s.sheets.inTransition
                    caught =
                        s.sheets.layers.lastOrNull()?.takeIf { r ->
                            !s.busy &&
                                (r.reversible ||
                                    (!r.closing &&
                                        (r.item is WalletFlight || r.item is RecordSource))) &&
                                r.progress > 0f &&
                                r.progress < 1f &&
                                !r.tracking &&
                                changes.first().position.y >= r.topY
                        }
                    caught?.let { r ->
                        origin = changes.first().position
                        from = r.progress
                        wasClosing = r.closing
                        blocked = true
                        moved = false
                        r.tracking = true
                        r.closing = false
                        owner = r
                        outside = false
                    }
                }
                if (owner !== s.stack.lastOrNull() || s.busy) blocked = true
                caught?.let { r ->
                    val delta = changes.first().position - origin
                    val travel = if (r.side == 0f) delta.y else r.side * delta.x
                    val span =
                        if (r.side != 0f) size.width.toFloat()
                        else if (r.item is WalletFlight) minOf(310f * density, size.width * .7f)
                        else r.panelHeight
                    if (kotlin.math.abs(travel) > viewConfiguration.touchSlop) moved = true
                    if (moved) r.progress = fraction(from - travel / span.coerceAtLeast(1f))
                    if (changes.none { it.pressed }) {
                        val close =
                            when {
                                moved -> r.progress < if (r.item is WalletFlight) .68f else .62f
                                r.item is WalletFlight -> !wasClosing
                                else -> wasClosing
                            }
                        r.releaseSpeed = 0f
                        if (close && s.stack.lastOrNull() === r) s.pop()
                        r.tracking = false
                        caught = null
                    }
                }
                if (blocked || outside) changes.forEach { it.consume() }
                down = changes.any { it.pressed }
                if (
                    !down &&
                        outside &&
                        !blocked &&
                        changes.all { it.position.y < (owner?.topY ?: 0f) }
                ) {
                    s.pop()
                }
            }
        }
    }
