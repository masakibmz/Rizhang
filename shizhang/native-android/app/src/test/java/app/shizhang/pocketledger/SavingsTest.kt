package app.shizhang.pocketledger

import java.time.LocalDateTime
import org.junit.Assert.*
import org.junit.Test

class SavingsTest {
    @Test
    fun retainedAndPhysicalDepositsAreDistinct() {
        var b = Book(newBook())
        b = checkedBook(b.saveAccount(null, "A", json("type" to 1), 50000L))
        b = checkedBook(b.saveAccount(null, "D", json("type" to 5), 0L))
        val request = SavingMove(deposit = "D")
        val funds = mapOf("A" to 12000L)
        b = checkedBook(b.moveSavings(request, funds, now()))
        assertEquals(50000L, b.balance("A"))
        assertEquals(0L, b.balance("D"))
        assertEquals(38000L, b.spendable("A"))
        b = checkedBook(b.moveSavings(request.copy(physical = true), funds, now()))
        assertEquals(38000L, b.balance("A"))
        assertEquals(12000L, b.balance("D"))
        assertEquals(50000L, b.knownBalances().sum())
        b = checkedBook(b.moveSavings(request.copy(take = true), funds, now()))
        assertEquals(0L, b.savedPair("A", "D"))
        assertEquals(38000L, b.spendable("A"))
    }

    @Test
    fun preserveMonthlyAnchor() {
        val f = LocalDateTime.parse("2024-01-31T09:00")
        assertEquals(LocalDateTime.parse("2024-02-29T09:00"), nextPlanTime(f, 3, f.plusDays(1)))
        assertEquals(LocalDateTime.parse("2024-03-31T09:00"), nextPlanTime(f, 3, f.plusDays(31)))
        assertNull(nextPlanTime(f, 0, f.plusMinutes(1)))
    }

    @Test
    fun multiSourceNoPartialWrite() {
        var b =
            Book(
                newBook()
                    .put(
                        "savingGoals",
                        listOf(json("id" to "G", "name" to "测试", "target" to 10000L)).array(),
                    )
            )
        for (k in listOf("A", "B")) b = Book(b.saveAccount(null, k, json("type" to 1), 10000))
        val spec = SavingMove(goal = "G")
        assertTrue(
            runCatching { b.moveSavings(spec, mapOf("A" to 4000L, "B" to 7000L), now()) }.isFailure
        )
        assertEquals(0L, b.goalSaved("G"))
        b = checkedBook(b.moveSavings(spec, mapOf("A" to 4000L, "B" to 6000L), now()))
        assertEquals(10000L, b.goalSaved("G"))
        assertEquals(20000L, b.knownBalances().sum())
        b =
            checkedBook(
                b.moveSavings(spec.copy(take = true), mapOf("A" to 2000L, "B" to 6000L), now())
            )
        assertEquals(2000L, b.goalSaved("G"))
    }
}
