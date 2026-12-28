package app.shizhang.pocketledger

import org.junit.Assert.*
import org.junit.Test

class RemovedAccountTest {
    private val name = "日用卡"
    private val card = json("type" to 1)

    private fun removedWithHistory(): Book {
        val opening = checkedBook(Book(newBook()).saveAccount(null, name, card, 80000))
        val original = checkedBook(opening.post(Bill(from = name, amount = 900)))
        return checkedBook(original.setRemoved(name, true))
    }

    @Test fun replacementDoesNotInheritHistoryAndRestoreDisambiguates() {
        val old = removedWithHistory()
        val key = old.freshAccountKey(name)
        val replacement = checkedBook(old.saveAccount(null, name, card, 12500))
        assertNotEquals(name, key)
        assertEquals(key, replacement.cards.first())
        assertEquals(name, replacement.accountName(key))
        assertEquals(12500L, replacement.balance(key))
        assertEquals(79100L, replacement.balance(name))
        assertTrue(replacement.accountRows[key].isNullOrEmpty())
        assertEquals(1, replacement.accountRows[name]?.size)
        assertThrows(IllegalArgumentException::class.java) { replacement.saveAccount(null, name, card, 0) }
        val restored = checkedBook(replacement.setRemoved(name, false))
        assertEquals(replacement.restoredTitle(name), restored.accountName(name))
        assertNotEquals(name, restored.accountName(name))
        assertEquals(name, restored.accountName(key))
        assertEquals(79100L, restored.balance(name))
    }

    @Test fun purgeCannotResurrectFromRowsOrMergeNamesakes() {
        val old = removedWithHistory()
        val b = checkedBook(old.saveAccount(null, name, card, 7700))
        val key = b.cards.first()
        assertThrows(IllegalArgumentException::class.java) { b.purgeRemovedAccount(key) }
        val cleared = checkedBook(b.purgeRemovedAccount(name))
        val reopened = checkedBook(org.json.JSONObject(cleared.raw.toString()))
        assertFalse(name in reopened.removed || name in reopened.allAccounts)
        assertFalse(reopened.wallet.has(name) || reopened.balances.has(name))
        assertFalse(name in reopened.raw.strings("cardOrder"))
        assertEquals(b.rows.single().id, reopened.rows.single().id)
        assertEquals(listOf(key), reopened.accounts)
        assertEquals(7700L, reopened.balance(key))
        assertEquals(key, reopened.suggested("支出", "餐饮", ""))
        assertThrows(IllegalArgumentException::class.java) { reopened.setRemoved(name, false) }
        assertThrows(IllegalArgumentException::class.java) { reopened.purgeRemovedAccount(name) }
        val removedAgain = checkedBook(reopened.setRemoved(key, true))
        val fresh = checkedBook(removedAgain.saveAccount(null, name, card, 3100))
        assertNotEquals(key, fresh.cards.first())
        assertEquals(3100L, fresh.balance(fresh.cards.first()))
    }

    @Test fun purgeBeforeCreatingReplacementKeepsTrashIndependent() {
        val prior = removedWithHistory()
        val bill = prior.rows.single()
        val trash = checkedBook(prior.moveToTrash(bill.id))
        val cleared = checkedBook(trash.purgeRemovedAccount(name))
        val replacement = checkedBook(cleared.saveAccount(null, name, card, 3000))
        val restored = checkedBook(replacement.recover(bill.id))
        assertFalse(name in restored.accounts)
        assertEquals(name, restored.rows.single().from)
        assertEquals(3000L, restored.balance(restored.accounts.single()))
        assertTrue(restored.trash.isEmpty())
    }

    @Test fun purgeEmptyCardRemovesAllAccountDataAndProtectsReserves() {
        val old = checkedBook(Book(newBook()).saveAccount(null, name, card, 0))
        val removed = checkedBook(old.setRemoved(name, true))
        val held = Book(removed.raw.patched("savingJournal" to
            listOf(json("account" to name, "delta" to 50)).array()))
        assertThrows(IllegalArgumentException::class.java) { held.purgeRemovedAccount(name) }
        val purged = checkedBook(removed.purgeRemovedAccount(name))
        assertFalse(purged.raw.toString().contains(name))
        assertEquals(name, purged.freshAccountKey(name))
    }
}
