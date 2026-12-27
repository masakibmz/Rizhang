package app.shizhang.pocketledger

import org.junit.Assert.*
import org.junit.Test

class PrivacyTest {
    @Test
    fun maskedRenameAndCoverNeverClearOrRebaseFunds() {
        for (credit in listOf(false, true)) {
            val kind = if (credit) 2 else 1
            val spec = json("type" to kind, "creditLimit" to if (credit) 234567L else null)
            val original =
                Book(newBook()).saveAccount(null, "A", spec, if (credit) -20000L else 50000L)
            val charged = Book(original).post(Bill(from = "A", amount = 15800L))
            val hidden = checkedBook(charged.patched("maskAmounts" to true))
            for (stale in listOf(null, 0L, 100L)) {
                val edited =
                    checkedBook(
                        hidden.saveAccount("A", "改名", json("type" to kind, "paint" to 2), stale)
                    )
                assertEquals("改名", edited.accountName("A"))
                assertEquals(hidden.balance("A"), edited.balance("A"))
                assertEquals(hidden.debts.toString(), edited.debts.toString())
                assertEquals(hidden.balances.toString(), edited.balances.toString())
                assertEquals(
                    hidden.wallet.dict("A").long("creditLimit"),
                    edited.wallet.dict("A").long("creditLimit"),
                )
                assertEquals("¥ ••••", money(edited.balance("A")!!, edited.hidden))
            }
            assertTrue(
                runCatching {
                        hidden.saveAccount("A", "改名", json("type" to if (credit) 1 else 2), null)
                    }
                    .isFailure
            )
        }
    }

    @Test
    fun maskedBookCanCreateAccountAndUnmaskedBookCanEdit() {
        val blank = checkedBook(newBook().patched("maskAmounts" to true))
        val created = checkedBook(blank.saveAccount(null, "A", json("type" to 1), 15800L))
        assertEquals(15800L, created.balance("A"))
        val visible = checkedBook(created.raw.patched("maskAmounts" to false))
        val edited = checkedBook(visible.saveAccount("A", "A", json("type" to 1), 10999L))
        assertEquals(10999L, edited.balance("A"))
    }
}
