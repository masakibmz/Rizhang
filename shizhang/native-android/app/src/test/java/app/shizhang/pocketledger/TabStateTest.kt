package app.shizhang.pocketledger

import org.junit.Assert.*
import org.junit.Test

class TabStateTest {
    @Test
    fun dayAndMonthKeepIndependentIdsAfterDataChanges() {
        val a = Bill()
        val b = Bill()
        val c = Bill()
        val state = TicketSelection()
        state.dayId = b.id
        state.monthId = a.id
        state.filter = "支出"
        repeat(200) {
            assertEquals(1, state.index(listOf(a, b), false))
            assertEquals(0, state.index(listOf(a, b), true))
            assertEquals(2, state.index(listOf(c, a, b), false))
            assertEquals(1, state.index(listOf(c, a, b), true))
            assertEquals(0, state.index(listOf(c), true))
            assertEquals(0, state.index(emptyList(), false))
            assertEquals("支出", state.filter)
        }
        assertEquals("全部", TicketSelection().filter)
    }

    @Test
    fun nestedSheetKeepsItsOwnDraftDuringReturn() {
        val layers = SheetStack()
        val entry = Route("entry")
        layers.push(entry)
        val draft = entry.retain("draft") { Draft() }
        repeat(200) {
            val sheet = Route("choice")
            layers.push(sheet)
            layers.pop()
            assertSame(draft, layers.active.single().retain("draft") { Draft() })
            layers.finish(sheet)
        }
    }
}
