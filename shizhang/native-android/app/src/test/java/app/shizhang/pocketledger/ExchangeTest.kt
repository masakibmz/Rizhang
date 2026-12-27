package app.shizhang.pocketledger

import java.io.File
import java.time.LocalDateTime
import org.json.JSONObject
import org.junit.Assert.*
import org.junit.Test

class ExchangeTest {
    private val library by lazy {
        JSONObject(File(System.getProperty("rz.artwork"), "RZLibrary.json").readText())
    }
    private val day = LocalDateTime.of(2026, 3, 1, 8, 21, 39)
    private val seed = Book(newBook().put("balances", json("微信" to 50000L, "支付宝" to 20000L)))

    @Test
    fun verbalMoneyAndDates() {
        val row = voiceDraft("昨晚吃火锅花了128块5用微信", seed, library, day)!!
        assertEquals(12850L, row.amount)
        assertEquals("餐饮", row.category)
        assertEquals("微信", row.from)
        assertEquals("2026-02-28 19:00:00", row.date)
        assertEquals(12850L, voiceAmount("一百二十八块五"))
        assertEquals(8005L, voiceAmount("八十元零五"))
        assertEquals(108L, voiceAmount("一块八分"))
        assertEquals(2579L, voiceAmount("二十五元七毛九分"))
        assertEquals(1200456L, voiceAmount("一万二千零四块五毛六"))
        assertEquals("2026-02-28 20:30:00", voiceDraft("昨晚八点半花了八元坐地铁", seed, library, day)!!.date)
        assertEquals("收入", voiceDraft("工资到账两千元", seed, library, day)!!.type)
        assertNull(voiceDraft("两次付款18元和20元", seed, library, day))
        assertNull(voiceDraft("尾号9999", seed, library, day))
        assertTrue(seed.rows.isEmpty())
    }

    @Test
    fun ocrRequiresPayment() {
        val row =
            ocrDraft(
                "支付成功\n商户名称：星巴克咖啡\n原价¥38.50\n优惠¥10.00\n实付金额：￥28.50\n付款方式 支付宝\n交易时间 2024年2月29日 20:19:01",
                seed,
                library,
                day,
            )!!
        assertEquals(2850L, row.amount)
        assertEquals("支付宝", row.from)
        assertEquals("饮品", row.category)
        assertEquals("2024-02-29 20:19:01", row.date)
        assertEquals(105025L, ocrDraft("收款成功\n+1,050.25\n付款方 北方商店", seed, library, day)!!.amount)
        assertEquals("退款", ocrDraft("银行卡账单\n退款成功\n退款金额\n３８．０９元", seed, library, day)!!.type)
        assertNull(ocrDraft("订单号 919191919191\n余额\n￥3721.47", seed, library, day))
        assertNull(ocrDraft("支付失败\n实付 100元", seed, library, day))
        assertNull(ocrDraft("实付100元\n实付50元", seed, library, day))
        assertTrue(seed.rows.isEmpty())
    }

    @Test
    fun templateAndOriginal() {
        val first = Bill(note = "饮品, 含\"冰\"\n第二行", amount = 1234, coupon = 45)
        val content = exportCsv(listOf(first, first.copy(id = uuid())))
        val table = csvRows(content.toString(Charsets.UTF_8))
        val plan = parseTable(table, seed, "demo.csv")
        assertTrue(plan.issues.isEmpty())
        assertEquals(2, plan.rows.size)
        assertEquals(first.note, plan.rows.first().note)
        assertEquals(1234L, plan.rows.first().amount)
        val after = checkedBook(plan.applyTable(false))
        assertEquals(0, parseTable(table, after, "demo.csv").rows.size)
        val head = listOf("ID", "时间", "类型", "金额", "币种", "汇率", "分类")
        val line = listOf("fixture", "2024-02-29 12:03:04", "支出", "42.50", "USD", "7.2", "餐饮")
        val p = parseTable(listOf(head, line), after, "test.xlsx")
        assertTrue(p.issues.isEmpty())
        assertEquals(30600L, p.rows.single().amount)
        val next = checkedBook(p.applyTable(false))
        assertEquals(0, parseTable(listOf(head, line), next, "test.xlsx").rows.size)
        val removed = checkedBook(checkedBook(next.moveToTrash("fixture")).purge(setOf("fixture")))
        assertEquals(1, parseTable(listOf(head, line), removed, "test.xlsx").skipped)
        assertTrue(
            parseTable(listOf(head, line + listOf("bad")), next, "bad.csv").issues.isNotEmpty()
        )
    }

    @Test
    fun externalIdentifiersAndTemplateMultiplicity() {
        val header = listOf("ID", "时间", "类型", "金额")
        val item = listOf("2026-03-18 01:12:35", "支出", "23.89")
        for (key in
            listOf("16D14B7E-C103-4905-8021-2373F082132B", "E-2025", "LEDGE-3", "00001000")) {
            val review = parseTable(listOf(header, listOf(key) + item), seed, "test.csv")
            assertTrue(review.issues.isEmpty())
            assertEquals(key, review.rows.single().id)
        }
        for (key in listOf("", "1.23E+18", "5.404e-9", "7e19")) {
            val review = parseTable(listOf(header, listOf(key) + item), seed, "test.csv")
            assertTrue(review.issues.isNotEmpty())
        }
        val batch = listOf(header.drop(1)) + List(1200) { item }
        val results = parseTable(batch, seed, "generated.csv")
        assertTrue(results.issues.isEmpty())
        assertEquals(1200, results.rows.map { it.id }.toSet().size)
        val imported = checkedBook(results.applyTable(false))
        assertEquals(0, parseTable(batch, imported, "again.csv").rows.size)
    }

    @Test
    fun mergeAndVersions() {
        val id = uuid()
        val row = Bill(amount = 750, note = "合成", date = "2026-02-28 00:00:01")
        val local = checkedBook(seed.post(row).put("revision", 1))
        val file = syncPacket(local, "default", id, -1)
        val second = checkedBook(mergeSyncPacket(seed, "default", file).changes!!)
        assertEquals(1, second.rows.size)
        assertEquals(0, mergeSyncPacket(second, "default", file).amount)
        val erased = checkedBook(local.moveToTrash(row.id).put("revision", 2))
        val edit = checkedBook(second.post(row.copy(amount = 820, original = 820), true))
        val delta = syncPacket(erased, "default", id, 1)
        assertTrue(runCatching { mergeSyncPacket(seed, "default", delta) }.isFailure)
        val gone = checkedBook(mergeSyncPacket(edit, "default", delta).changes!!)
        assertTrue(gone.rows.isEmpty())
        assertEquals(1, gone.trash.size)
        assertEquals(0, mergeSyncPacket(gone, "default", file).amount)
        val restored = checkedBook(gone.recover(row.id))
        assertEquals(1, restored.rows.size)
        assertTrue(runCatching { mergeSyncPacket(seed, uuid(), file) }.isFailure)
    }

    @Test
    fun nativeFilesWhenProvided() {
        val path = System.getProperty("rz.interop") ?: return
        val dir = File(path)
        val original = unpackBackup(File(dir, "native.backup").readBytes())
        assertTrue(original.verified)
        assertEquals(2, original.book.rows.size)
        assertEquals(1, original.photos.size)
        assertEquals(1584L, original.book.rows.sumBills().expense)
        val sync = mergeSyncPacket(Book(newBook()), "default", File(dir, "native.sync").readBytes())
        assertEquals(2, sync.amount)
        val change =
            original.book.post(
                Bill(type = "收入", category = "工资", amount = 12500L, from = "甲", note = "安卓新增")
            )
        val updated = checkedBook(change.put("revision", original.book.revision + 1))
        File(dir, "android.backup").writeBytes(portable(updated) { original.photos.getValue(it) })
        File(dir, "android.sync").writeBytes(syncPacket(updated, "default", uuid(), -1))
    }
}
