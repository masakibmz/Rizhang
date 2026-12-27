package app.shizhang.pocketledger

import java.time.LocalDate
import org.junit.Assert.*
import org.junit.Test

class AccountPanelTest {
    private fun credit(manual: Boolean): Book {
        var b = Book(newBook())
        val rule =
            if (manual)
                json(
                    "id" to "m1",
                    "amount" to 10000L,
                    "due" to "2024-03-18",
                    "since" to "2024-03-01",
                )
            else json("automatic" to true, "day" to 31, "dueDay" to 9)
        b = Book(b.saveAccount(null, "C", json("type" to 2, "statement" to rule), -50000L))
        return Book(b.saveAccount(null, "A", json("type" to 1), 100000L))
    }

    @Test
    fun manualLinksAndFee() {
        var b = credit(true)
        val r =
            Bill(
                type = "还款",
                from = "A",
                to = "C",
                category = "",
                amount = 5000,
                fee = 100,
                date = "2024-03-12 09:00:00",
            )
        b = checkedBook(b.post(r))
        assertEquals("m1", b.byId.getValue(r.id).data.str("statementID"))
        assertEquals(5100L, b.dueNow(LocalDate.parse("2024-03-18")).single().second.remaining)
        assertEquals(10000L, Book(b.moveToTrash(r.id)).cycles("C").single().remaining)
    }

    @Test
    fun paymentCoversTwoCyclesAndRefundGoesToOriginal() {
        var b = credit(false)
        val first = Bill(from = "C", amount = 3200, date = "2024-01-31 12:00:00")
        val second = Bill(from = "C", amount = 2100, date = "2024-02-10 09:00:00")
        val refund =
            Bill(
                type = "退款",
                ref = second.id,
                from = "C",
                amount = 1100,
                date = "2024-02-11 09:00:00",
            )
        for (r in listOf(first, second, refund)) b = checkedBook(b.post(r))
        assertEquals(3200L, b.cycles("C").first().remaining)
        val p = Bill(type = "还款", from = "A", to = "C", amount = 3900, date = "2024-03-01 09:00:00")
        b = checkedBook(b.post(p))
        assertEquals(3900L, b.cycles("C").sumOf { it.applied[p.id] ?: 0L })
        assertEquals(300L, b.cycles("C").sumOf { it.remaining })
    }
}
