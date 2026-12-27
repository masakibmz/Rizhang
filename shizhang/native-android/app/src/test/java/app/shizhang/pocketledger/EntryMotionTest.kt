package app.shizhang.pocketledger

import org.junit.Assert.*
import org.junit.Test

class EntryMotionTest {
    @Test
    fun keypad() {
        for (w in 320..440) for (h in 440..850) {
            val e = EntryMetrics(w.toFloat(), h.toFloat())
            assertTrue(e.keyHeight in 42f..57f)
            assertTrue(e.margin in 12..18)
            assertTrue(e.keys + e.head + 2 * e.meta + 44 <= maxOf(442, h))
        }
        assertEquals(4, categoryColumns(15, 4))
        assertEquals(5, categoryColumns(16, 4))
    }

    @Test
    fun depositKeepsCustody() {
        var b = Book(newBook())
        for ((i, name) in listOf("A", "B", "储蓄").withIndex()) b =
            Book(
                b.saveAccount(
                    null,
                    name,
                    json("type" to if (i == 2) 5 else 1),
                    if (i == 2) 0L else 10000L,
                )
            )
        val deposit =
            Bill(
                type = "转账",
                from = "A",
                to = "储蓄",
                amount = 3500L,
                data = json("savingsFlow" to 1),
            )
        b = checkedBook(b.post(deposit))
        assertEquals(3500L, b.savedPair("A", "储蓄"))
        assertEquals(10000L, b.balance("A"))
        val restore =
            Bill(
                type = "转账",
                from = "储蓄",
                to = "B",
                amount = 2000L,
                data = json("savingsFlow" to -1),
            )
        assertTrue(runCatching { b.post(restore) }.isFailure)
        b = checkedBook(b.post(restore.copy(to = "A")))
        assertEquals(1500L, b.savedPair("A", "储蓄"))
        assertTrue(runCatching { b.moveToTrash(deposit.id) }.isFailure)
    }
}
