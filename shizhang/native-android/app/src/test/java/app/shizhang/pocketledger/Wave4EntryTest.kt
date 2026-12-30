package app.shizhang.pocketledger

import androidx.compose.runtime.mutableStateOf
import kotlinx.coroutines.*
import org.junit.Assert.*
import org.junit.Test

class Wave4EntryTest {
    @Test
    fun arithmeticUsesMinorUnitsAndResetsAfterEquals() {
        assertEquals("1 2 3 删除 4 5 6 + 7 8 9 − . 0 00 完成", entryKeys.joinToString(" "))
        val a = "12.30+4.05".fold(EntryAmount()) { state, c -> state.press(c.toString()) }
        assertEquals("12.30 + 4.05", a.display)
        assertEquals(1635L, a.result)
        assertEquals("=", a.action)
        val b = a.press("−").press("6")
        assertEquals(1035L, b.result)
        assertEquals("完成", b.press("=").action)
        assertEquals("10.35", b.press("=").digits)
        assertEquals("3", b.press("=").press("3").digits)
        assertEquals("16.35", b.press("删除").press("删除").digits)
        assertEquals(480L, CLEAR_HOLD_MS)
        assertEquals(EntryAmount(), b.press("清空"))
        assertEquals("0.00", EntryAmount().press(".").press("00").press("1").digits)
        assertThrows(IllegalArgumentException::class.java) {
            EntryAmount("1").press("−").press("2").press("=")
        }
        assertThrows(IllegalArgumentException::class.java) {
            EntryAmount(decimal(MAX_MONEY)).press("+").press("1").press("=")
        }
    }

    @Test
    fun typeSpecificFieldsAndPickedAreRestoredWhileNotesAreShared() {
        val book = Book(newBook())
        val form = EntryForm(Draft(Bill(from = "A", category = "旅行", sub = "住宿")))
        form.picked = true
        form.coupon = 10
        form.switchTo("收入", book) { "工资" }
        assertFalse(form.picked)
        form.row = form.row.copy(category = "兼职", note = "共用备注")
        form.switchTo("转账", book) { "" }
        form.fee = 90L
        form.switchTo("支出", book) { "其他" }
        assertEquals("旅行", form.row.category)
        assertEquals("住宿", form.row.sub)
        assertEquals("共用备注", form.row.note)
        assertTrue(form.picked)
        assertEquals(10L, form.coupon)
        form.switchTo("收入", book) { "其他" }
        assertFalse(form.picked)
        assertEquals("兼职", form.row.category)
        form.switchTo("转账", book) { "" }
        assertEquals(90L, form.fee)
    }

    @Test
    fun liftIgnoresJitterAndResetsOnce() {
        val lift = EntryLift()
        assertNull(lift.update(520f, 720f, 0f, true))
        assertEquals(109f, lift.update(520f, 720f, 300f, true))
        assertNull(lift.update(520f, 720f, 300.5f, true))
        assertEquals(110f, lift.update(520f, 720f, 301f, true))
        assertEquals(0f, lift.update(520f, 720f, 0f, false))
        assertNull(lift.update(520f, 720f, 0f, false))
        val short = EntryMetrics(320f, 450f, true)
        assertEquals(160f, short.grid)
        assertTrue(short.end > 450)
    }

    @Test
    fun scanAlwaysReleasesAndStaleRoutesCannotOverwrite() = runBlocking {
        val scan = ScanRequest()
        val nav = NavigationStack()
        val entry = Route("entry", item = Draft())
        nav.open(entry)
        scan.run {
            assertTrue(scan.reading)
            return@run
        }
        assertFalse(scan.reading)
        scan.run {
            nav.open(Route("categories"))
            assertFalse(nav.deliverCapture(entry, Bill(amount = 20), "截图识别"))
        }
        assertFalse(scan.reading)
        val pending =
            launch(start = CoroutineStart.UNDISPATCHED) { scan.run { awaitCancellation() } }
        assertTrue(scan.reading)
        pending.cancelAndJoin()
        assertFalse(scan.reading)
        assertTrue(runCatching { scan.run { error("decode") } }.isFailure)
        assertFalse(scan.reading)
        nav.pop()
        nav.pop()
        assertFalse(nav.deliverCapture(entry, Bill(amount = 20), "截图识别"))
    }

    @Test
    fun earlyFinalCannotCommitUntilReleaseInside() {
        val inside = VoiceHold.Inside.result()
        assertEquals(VoiceHold.Inside, inside)
        val outside = inside.move(false).result()
        assertEquals(VoiceHold.Outside, outside)
        assertEquals(VoiceHold.Cancel, outside.release(true))
        assertEquals(VoiceHold.Cancel, outside.release(false))
        assertEquals(VoiceHold.Submit, outside.move(true).release(true))
        assertEquals(VoiceHold.Waiting, inside.release(false))
        assertEquals(VoiceHold.Submit, inside.release(false).result())
        assertEquals(VoiceHold.Idle, VoiceHold.Idle.result())
    }

    @Test
    fun capturesKeepOwnerAndManualMetadata() {
        val nav = NavigationStack()
        val row = Bill(type = "转账", to = "old", tags = "出差", flag = "不计预算", photos = listOf(uuid()))
        val entry = Route("entry", item = Draft(row))
        nav.open(entry)
        val form = entry.entryForm
        form.calculator = EntryAmount("7").press("+")
        form.drafts["转账"] = KindDraft(row, 100, 0, true)
        val voice = Route("voice")
        nav.open(voice)
        assertTrue(nav.deliverCapture(voice, Bill(amount = 999), "语音识别"))
        assertFalse(nav.deliverCapture(voice, Bill(amount = 888), "语音识别"))
        assertTrue(form.canCapture)
        assertEquals(999L, form.calculator.result)
        assertEquals("完成", form.calculator.action)
        assertTrue(form.drafts.isEmpty())
        assertTrue(nav.deliverCapture(entry, Bill(amount = 111, note = "午餐"), "截图识别"))
        assertSame(entry, nav.active.single())
        assertEquals("午餐", form.row.note)
        assertEquals("", form.row.to)
        assertEquals(row.tags, form.row.tags)
        assertEquals(row.flag, form.row.flag)
        assertEquals(row.photos, form.row.photos)
        assertFalse(nav.deliverCapture(entry, Bill(amount = 500, currency = "USD"), "截图识别"))
        val shortcut = NavigationStack()
        shortcut.open(voice.copy())
        assertTrue(shortcut.deliverCapture(shortcut.active.single(), Bill(amount = 42), "语音识别"))
        assertEquals("entry", shortcut.active.single().name)
    }

    @Test
    fun editorReturnsToListPreservingQueryAndTab() {
        val book = Book(newBook())
        val nav = NavigationStack()
        val row =
            Bill(
                amount = 600,
                note = "午餐",
                data = json("statementID" to "old", "origin" to "qianji"),
                photos = listOf(uuid()),
                ref = "old",
            )
        val copy = book.repeatDraft(row)
        assertNotEquals(row.id, copy.row.id)
        assertEquals("", copy.row.ref)
        assertEquals(row.amount, copy.row.amount)
        assertTrue(copy.row.photos.isEmpty())
        assertEquals(0, copy.row.data.length())
        nav.select(RizhangTab.Report)
        val trend = Route("trend")
        val list = Route("list", item = ListFilter("分类明细", include = { it.category == "餐饮" }))
        nav.open(trend)
        nav.open(list)
        val query = list.retain("query") { mutableStateOf("午餐") }
        repeat(2) {
            nav.open(Route("detail", row.id))
            val entry = Route("entry", item = Draft(row, true))
            nav.open(entry)
            assertTrue(nav.finishEntry(entry, row, true, false, book))
            assertEquals(listOf(trend, list), nav.active)
            assertEquals(RizhangTab.Report, nav.tab)
            assertEquals("午餐", query.value)
        }
        val again = Route("entry", item = copy)
        nav.open(again)
        assertTrue(nav.finishEntry(again, copy.row, false, true, book))
        assertEquals(copy.row.id, list.retain("focusID") { mutableStateOf("") }.value)
        val other = Route("entry", item = copy)
        nav.open(other)
        assertFalse(nav.finishEntry(other, copy.row.copy(note = "晚餐"), false, true, book))
    }
}
