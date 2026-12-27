package app.shizhang.pocketledger

import org.junit.Assert.*
import org.junit.Test

class SheetStackTest {
    @Test
    fun rapidInterruptionsRetainBackdropAndOnlyRemoveExitedRoute() {
        val stack = SheetStack()
        repeat(200) { i ->
            val page = Route("detail")
            stack.push(page)
            assertTrue(stack.inTransition)
            page.progress = (i + 1) / 200f
            val last = stack.coverage
            stack.pop()
            assertEquals(last, stack.coverage)
            assertTrue(stack.active.isEmpty())
            assertSame(page, stack.layers.single())
            page.progress = 0f
            stack.finish(page)
            assertEquals(0f, stack.coverage)
            assertFalse(stack.inTransition)
        }
    }

    @Test
    fun chainedChoiceDoesNotDropParentOrNewDestination() {
        val stack = SheetStack()
        val entry = Route("entry")
        val first = Route("choice")
        val replacement = Route("choice")
        stack.push(entry)
        entry.progress = 1f
        stack.push(first)
        first.progress = 1f
        stack.pop()
        stack.push(replacement)
        first.progress = .5f
        replacement.progress = .5f
        assertEquals(listOf(entry, replacement), stack.active)
        assertEquals(1f, stack.coverage)
        stack.finish(first)
        stack.finish(first)
        assertSame(replacement, stack.active.last())
        stack.closeAll()
        assertTrue(stack.active.isEmpty())
        stack.reset()
        assertTrue(stack.layers.isEmpty())
    }
}
