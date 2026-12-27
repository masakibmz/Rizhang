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
        get() = retained.any { it.closing || it.progress < 1f }

    fun push(route: Route) {
        retained.add(route)
    }

    fun pop() {
        active.lastOrNull()?.closing = true
    }

    fun closeAll() {
        retained.forEach { it.closing = true }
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
            while (true) {
                val changes = awaitPointerEvent(PointerEventPass.Initial).changes
                if (!down) {
                    if (changes.none { it.pressed }) continue
                    owner = s.stack.lastOrNull()
                    outside = owner?.let { changes.first().position.y < it.topY } == true
                    blocked = s.busy || s.sheets.inTransition
                }
                if (owner !== s.stack.lastOrNull() || s.busy) blocked = true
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
