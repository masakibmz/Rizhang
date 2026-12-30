package app.shizhang.pocketledger

import java.nio.file.Files
import java.time.LocalDate
import org.junit.Assert.*
import org.junit.Test

class Wave4FundingTest {
    private fun seed(): Book {
        val goal = json("id" to "D", "name" to "旅行", "target" to 20000)
        var b = Book(newBook().put("savingGoals", listOf(goal).array()))
        for (key in listOf("A", "B", "D")) {
            val deposit = key == "D"
            b =
                Book(
                    b.saveAccount(
                        null,
                        key,
                        json("type" to if (deposit) 5 else 1),
                        if (deposit) 0L else 10000L,
                    )
                )
        }
        b = Book(b.goalChange("D", "A", 3000))
        b = Book(b.goalChange("D", "B", 6000))
        return checkedBook(
            b.post(
                Bill(
                    type = "转账",
                    category = "",
                    from = "A",
                    to = "D",
                    amount = 5000,
                    data = json("savingsFlow" to 1),
                )
            )
        )
    }

    @Test
    fun payerStatusAndSingleGoalAreCheckedBeforePosting() {
        val b = seed()
        assertTrue(b.paymentStatus("A", 1500, false).startsWith("可支付 "))
        assertTrue(b.paymentStatus("A", 3000, false).startsWith("可取回补足 "))
        assertTrue(b.paymentStatus("A", 11000, false).startsWith("实际余额不足 "))
        assertTrue(b.paymentStatus("B", 5000, true).contains("••••"))
        assertEquals("未填写余额", b.paymentStatus("X", 5000, false))
        val row = Bill(from = "B", amount = 6000)
        val plan = EntryProposal(b, row)
        val source = plan.issues.single().sources.single()
        val saved = checkedBook(plan.post(b, row, mapOf("B" to listOf(source))))
        assertEquals(7000L, saved.goalSaved("D"))
        assertEquals(0L, saved.spendable("B"))
        assertEquals(b.rows.size + 1, saved.rows.size)
        val fx = row.priced(1000, 0, 0, "USD", Rate.parse("6"))
        val reviewed = EntryProposal(b, fx)
        val revised = row.priced(1000, 0, 0, "USD", Rate.parse("7"))
        assertThrows(IllegalArgumentException::class.java) {
            reviewed.post(b, revised, mapOf("B" to listOf(source)))
        }
    }

    @Test
    fun autoReleaseChecksOrderCapsIdentityAmountAndSnapshot() {
        val b = seed()
        val row = Bill(amount = 7200, from = "A")
        val plan = EntryProposal(b, row)
        val issue = plan.issues.single()
        assertEquals(5200L, issue.deficit)
        val sources = issue.sources
        assertEquals(listOf(true, false), sources.map { it.goal })
        assertEquals(listOf(3000L, 5000L), sources.map { it.amount })
        val all = mapOf("A" to sources)
        for (invalid in
            listOf(
                sources.reversed(),
                sources.take(1),
                sources.takeLast(1),
                listOf(sources.first().copy(amount = 6000)),
                sources + sources,
            )) {
            assertThrows(IllegalArgumentException::class.java) {
                plan.post(b, row, mapOf("A" to invalid))
            }
        }
        assertThrows(IllegalArgumentException::class.java) { plan.post(Book(b.raw), row, all) }
        assertThrows(IllegalArgumentException::class.java) {
            plan.post(b, row.copy(amount = 7201), all)
        }
        assertThrows(IllegalArgumentException::class.java) { plan.post(b, row, emptyMap()) }
        val saved = checkedBook(plan.post(b, row, all))
        assertEquals(0L, saved.spendable("A"))
        assertEquals(2800L, saved.balance("A"))
        assertEquals(2800L, saved.savedPair("A", "D"))
        assertEquals(6000L, saved.goalSaved("D"))
        assertEquals(3, saved.rows.size)
        assertEquals(9000L, b.goalSaved("D"))
        assertFalse(b.shortfalls(row.copy(amount = 10001)).single().canRelease)
        assertTrue(b.shortfalls(row.copy(amount = 2000)).isEmpty())
    }

    @Test
    fun editingIncomeCanRequireTwoPayers() {
        val initial = seed()
        val old = Bill(type = "收入", from = "B", amount = 6000)
        val withIncome = Book(initial.post(old))
        val b = checkedBook(withIncome.goalChange("D", "B", 5000))
        val edited = old.copy(type = "支出", from = "A", amount = 4500, original = 4500)
        val plan = EntryProposal(b, edited, true)
        assertEquals(listOf("A", "B"), plan.issues.map { it.key })
        assertEquals(listOf(2500L, 1000L), plan.issues.map { it.deficit })
        val choices = plan.issues.associate { it.key to listOf(it.sources.last()) }
        assertThrows(IllegalArgumentException::class.java) { plan.post(b, edited, choices - "B") }
        val saved = checkedBook(plan.post(b, edited, choices))
        assertEquals(0L, saved.spendable("A"))
        assertEquals(0L, saved.spendable("B"))
        assertEquals(2500L, saved.savedPair("A", "D"))
        assertEquals("支出", saved.byId.getValue(old.id).type)
        val deposit = initial.rows.single()
        val replace = deposit.copy(type = "支出", to = "", amount = 8000, original = 8000)
        assertTrue(initial.shortfalls(replace).single().sources.all { it.goal })
    }

    @Test
    fun todayIncludesArrearsAndExcludesUpcomingPayments() {
        val rule = json("automatic" to true, "day" to 31, "dueDay" to 9)
        var b = Book(seed().saveAccount(null, "C", json("type" to 2, "statement" to rule), 0))
        for (month in 1..3) {
            b =
                Book(
                    b.post(
                        Bill(from = "C", date = "2024-0$month-01 10:00:00", amount = 1000L * month)
                    )
                )
        }
        val bill = b.dueCycle("C", LocalDate.parse("2024-03-09"))!!
        assertEquals(3000L, bill.remaining)
        assertEquals("auto:2024-01-31", bill.id)
        assertNull(b.dueCycle("C", LocalDate.parse("2024-03-10")))
    }

    @Test
    fun dateOnlyReminderAllowsAnExplicitPaymentOnlyOnce() {
        val rule = json("due" to today(), "since" to today())
        val b = Book(seed().saveAccount(null, "C", json("type" to 2, "statement" to rule), -9000))
        val bill = b.dueNow(LocalDate.now()).single().second
        val payment = Bill(type = "还款", from = "B", to = "C", amount = 5000)
        PaymentSuggestion("C", bill, 5000, dueToday = true).validate(b, payment)
        val plan = EntryProposal(b, payment)
        val saved = checkedBook(plan.post(b, payment, mapOf("B" to plan.issues.single().sources)))
        assertTrue(saved.dueNow(LocalDate.now()).isEmpty())
    }

    @Test
    fun duePaymentRechecksStatementAndUndoesAllReleases() {
        val rule = json("id" to "bill", "since" to today(), "due" to today(), "amount" to 7000)
        val b = Book(seed().saveAccount(null, "C", json("type" to 2, "statement" to rule), -7000))
        val cycle = b.dueNow(LocalDate.now()).single().second
        val ticket = PaymentSuggestion("C", cycle, 7000, dueToday = true)
        val row = Bill(type = "还款", category = "", from = "A", to = "C", amount = 7000)
        ticket.validate(b, row)
        assertThrows(IllegalArgumentException::class.java) {
            ticket.copy(day = "2000-01-01").validate(b, row)
        }
        assertThrows(IllegalArgumentException::class.java) {
            ticket.validate(b, row.copy(amount = 7001))
        }
        assertThrows(IllegalArgumentException::class.java) {
            ticket.validate(b, row.copy(from = "C"))
        }
        val plan = EntryProposal(b, row)
        val saved = checkedBook(plan.post(b, row, mapOf("A" to plan.issues.single().sources)))
        assertEquals("bill", saved.byId.getValue(row.id).data.str("statementID"))
        assertTrue(saved.dueNow(LocalDate.now()).isEmpty())
        assertThrows(IllegalArgumentException::class.java) { ticket.validate(saved, row) }
        val undo = checkedBook(saved.undoPosting(b, saved))
        assertEquals(7000L, undo.dueNow(LocalDate.now()).single().second.remaining)
        assertEquals(b.journal.size, undo.journal.size)
        assertEquals(b.rows.size, undo.rows.size)
        assertEquals(b.spendable("A"), undo.spendable("A"))
        assertThrows(IllegalArgumentException::class.java) { undo.undoPosting(b, saved) }
    }

    @Test
    fun photosDoNotRewriteImportedAccountsOrReorderEqualTimestamps() {
        val first = Bill(type = "收入", amount = 30, from = "未核对", data = json("origin" to "qianji"))
        val second = first.copy(id = uuid(), amount = 100, original = 100)
        val b = checkedBook(newBook().put("rows", listOf(first.toJson(), second.toJson()).array()))
        val old = b.byId.getValue(second.id)
        assertTrue(EntryProposal(b, old, true).unchanged)
        val edited = old.copy(photos = listOf(uuid()))
        val result = checkedBook(EntryProposal(b, edited, true).post(b, edited, emptyMap()))
        assertEquals(listOf(first.id, second.id), result.rows.map { it.id })
        assertFalse(result.rows.last().data.flag("edited"))
        assertEquals(edited.photos, result.rows.last().photos)
        assertNull(result.balance("未核对"))
    }

    @Test
    fun failedPhotoStagingCannotPublishPartialChanges() {
        val dir = Files.createTempDirectory("rz-wave4-test").toFile()
        try {
            val files = BookFiles(dir)
            files.open()
            val b = files.publish(seed().raw)
            val ids = listOf(uuid(), uuid())
            val row = Bill(amount = 8100, from = "A", photos = ids)
            val plan = EntryProposal(b, row)
            val raw = plan.post(b, row, mapOf("A" to plan.issues.single().sources))
            val jpg = byteArrayOf(-1, -40, 12, -1, -39)
            assertThrows(IllegalArgumentException::class.java) {
                files.publishEntry(raw, mapOf(ids.first() to jpg, ids.last() to byteArrayOf(0)))
            }
            assertSame(b, files.current)
            assertFalse(files.photo(ids.first()).exists())
            val saved = files.publishEntry(raw, ids.associateWith { jpg })
            assertEquals(b.revision + 1, saved.revision)
            assertEquals(ids.toSet(), saved.photoIds())
            assertTrue(ids.all { files.photo(it).exists() })
            val restored = files.publish(saved.undoPosting(b, saved))
            assertTrue(restored.photoIds().isEmpty())
            assertEquals(b.rows.size, restored.rows.size)
            assertEquals(b.goalSaved("D"), restored.goalSaved("D"))
            assertEquals(b.savedPair("A", "D"), restored.savedPair("A", "D"))
        } finally {
            dir.deleteRecursively()
        }
    }
}
