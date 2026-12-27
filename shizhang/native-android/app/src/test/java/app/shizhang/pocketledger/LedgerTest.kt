package app.shizhang.pocketledger

import java.io.File
import java.nio.file.Files
import java.time.LocalDate
import org.json.JSONObject
import org.junit.Assert.*
import org.junit.Test

class LedgerTest {
    @Test
    fun legacySavingsDoesNotDoubleCount() {
        val reserve =
            Bill(type = "转账", from = "甲", to = "留存", amount = 3200, data = json("savingsFlow" to 1))
        val source =
            newBook()
                .put("balances", json("甲" to 10000, "留存" to 0))
                .put("rows", listOf(reserve.toJson()).array())
                .put("wallet", json("甲" to json("type" to 1), "留存" to json("type" to 5)))
        val book = checkedBook(source)
        assertEquals(10000L, book.knownBalances().sum())
        assertEquals(6800L, book.spendable("甲"))
        assertEquals(0L, book.spendable("留存"))
        assertEquals(10000L, book.balance("甲"))
        assertEquals(3200L, book.funds("留存"))
        assertTrue(runCatching { book.post(Bill(amount = 101, from = "留存")) }.isFailure)
        val updated = checkedBook(book.calibrate("甲", 12000L))
        assertEquals(12000L, updated.knownBalances().sum())
        assertEquals(8800L, updated.funds("甲"))
    }

    @Test
    fun startsEmpty() {
        val b = checkedBook(newBook())
        assertTrue(
            b.rows.isEmpty() && b.accounts.isEmpty() && b.trash.isEmpty() && b.goals.isEmpty()
        )
        assertTrue(
            !b.hidden && b.muted && b.budget == 0L && b.plans.isEmpty() && b.journal.isEmpty()
        )
        assertFalse(b.raw.has("debtSeedVersions") || b.raw.has("pendingExpenses"))
        val row = Bill(amount = 675, category = "交通")
        assertEquals(675L, checkedBook(b.post(row)).rows.sumBills().expense)
        assertEquals("", row.from)
    }

    @Test
    fun centsAndRates() {
        assertEquals(12850L, parseCents("128.5"))
        assertNull(parseCents("0.999"))
        assertNull(parseCents("10000000000"))
        val r = Rate.parse("7.245")!!
        assertEquals(725L, r.convert(100))
        assertEquals(1449L, r.convert(200))
        assertTrue(runCatching { r.convert(MAX_MONEY) }.isFailure)
        val row = Bill().priced(200, 0, 0, "USD", r)
        val b = checkedBook(Book(newBook()).post(row))
        assertEquals("7.245", b.rows.single().rate!!.text())
        assertEquals(1449L, b.rows.sumBills().expense)
        assertEquals(200L, b.rows.single().original)
    }

    @Test
    fun cashFlowAndRecovery() {
        var b = Book(newBook())
        b = Book(b.saveAccount(null, "甲", json("type" to 1), 10000L))
        b = Book(b.saveAccount(null, "乙", json("type" to 3), 0L))
        val transfer = Bill(type = "转账", from = "甲", to = "乙").priced(3000, 101, 1, BASE, null)
        b = checkedBook(b.post(transfer))
        assertEquals(7000L, b.balance("甲"))
        assertEquals(2900L, b.balance("乙"))
        assertEquals(101L, b.rows.sumBills().expense)
        val debit = Bill(from = "甲", amount = 2000)
        b = checkedBook(b.post(debit))
        val refund = Bill(type = "退款", amount = 200, from = "甲", ref = debit.id)
        b = checkedBook(b.post(refund))
        assertEquals(5200L, b.balance("甲"))
        assertTrue(runCatching { b.moveToTrash(debit.id) }.isFailure)
        assertTrue(runCatching { b.post(refund.copy(id = uuid(), amount = 1900)) }.isFailure)
        b = checkedBook(b.moveToTrash(refund.id))
        assertEquals(5000L, b.balance("甲"))
        b = checkedBook(b.recover(refund.id))
        assertEquals(1901L, b.rows.sumBills().expense)
        b = checkedBook(b.purge(emptySet()))
        assertEquals(3, b.rows.size)
    }

    @Test
    fun restoreAndIsolate() {
        val dir = Files.createTempDirectory("rz-empty-").toFile()
        try {
            val f = BookFiles(dir)
            val b = f.open()
            assertEquals(0, b.accounts.size)
            val photo = f.storePhoto(byteArrayOf(-1, -40, 1, 2, 3, -1, -39))
            val row = Bill(amount = 1777, photos = listOf(photo))
            f.publish(b.post(row))
            val saved = unpackBackup(f.export())
            assertTrue(saved.verified)
            val bad = JSONObject(String(f.export())).put("budget", 500)
            assertTrue(runCatching { unpackBackup(bad.toString().toByteArray()) }.isFailure)
            assertTrue(runCatching { f.restore(saved) }.isFailure)
            val next = f.nameBook(null, "第二本")
            assertTrue(next.rows.isEmpty() && next.accounts.isEmpty())
            val restored = f.restore(saved)
            assertEquals(1777L, restored.rows.single().amount)
            assertNotEquals(photo, restored.rows.single().photos.single())
            assertEquals(1777L, f.switch("default").rows.single().amount)
            f.publish(f.current.raw.patched("maskAmounts" to true, "muteEffects" to false))
            assertTrue(BookFiles(dir).open().hidden)
            File(dir, "default/slot0.json").writeText("bad")
            assertEquals(1777L, BookFiles(dir).open().rows.single().amount)
            File(dir, "default/slot1.json").writeText("bad")
            assertTrue(runCatching { BookFiles(dir).open() }.isFailure)
        } finally {
            dir.deleteRecursively()
        }
    }

    @Test
    fun creditAndGoals() {
        var b = Book(newBook())
        b = checkedBook(b.saveAccount(null, "现金", json("type" to 3), 12000L))
        b =
            checkedBook(
                b.saveAccount(
                    null,
                    "信用卡",
                    json(
                        "type" to 2,
                        "statement" to json("day" to 31, "dueDay" to 9, "automatic" to true),
                    ),
                    0L,
                )
            )
        b = checkedBook(b.post(Bill(from = "信用卡", amount = 3000, date = "2024-02-29 12:59:59")))
        val cycle = b.cycles("信用卡", LocalDate.of(2024, 3, 1)).single()
        assertEquals("2024-02-29", cycle.end.toString())
        assertEquals("2024-03-09", cycle.due.toString())
        val goal = json("id" to "a", "target" to 6000L, "name" to "测试")
        val plan =
            json(
                "id" to "b",
                "goal" to "a",
                "account" to "现金",
                "amount" to 2600L,
                "enabled" to true,
                "cycle" to 3,
                "first" to "2024-01-31 12:00:00",
                "next" to "2024-01-31 12:00:00",
            )
        b =
            checkedBook(
                b.raw.patched(
                    "savingGoals" to listOf(goal).array(),
                    "savingPlans" to listOf(plan).array(),
                )
            )
        b = checkedBook(b.runDuePlans("2024-04-01 12:00:00")!!)
        assertEquals(6000L, b.funds("现金"))
        assertEquals(12000L, b.balance("现金"))
        assertEquals(6000L, b.goalSaved("a"))
        assertNull(b.runDuePlans())
        assertTrue(runCatching { b.post(Bill(from = "现金", amount = 6100L)) }.isFailure)
    }
}
