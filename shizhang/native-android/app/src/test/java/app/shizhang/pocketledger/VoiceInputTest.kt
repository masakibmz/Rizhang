package app.shizhang.pocketledger

import java.io.File
import java.time.LocalDateTime
import org.json.JSONObject
import org.junit.Assert.*
import org.junit.Test

class VoiceInputTest {
    private val library by lazy {
        JSONObject(File(System.getProperty("rz.artwork"), "RZLibrary.json").readText())
    }
    private val ref = LocalDateTime.of(2026, 1, 1, 9, 30, 20)
    private val empty = Book(newBook())

    private fun parse(phrase: String, book: Book = empty) =
        checkNotNull(voiceDraft(phrase, book, library, ref)) { phrase }

    @Test
    fun numbersWithoutUnitsAndColonAreAmounts() {
        for (text in listOf("花了十三", "十三", "13")) {
            val bill = parse(text)
            assertEquals(1300L, bill.amount)
            assertEquals("", bill.note)
        }
        for (text in listOf("十二点三八", "花了12:38", "花了12：38", "12:38", "１２．３８")) {
            val bill = parse(text)
            assertEquals(text, 1238L, bill.amount)
            assertEquals(text, "2026-01-01 09:30:20", bill.date)
            assertEquals("", bill.note)
        }
        for (text in listOf("咖啡十二点三八", "花了12.38买咖啡", "花了12:38买的咖啡")) {
            val bill = parse(text)
            assertEquals(1238L, bill.amount)
            assertEquals("咖啡", bill.note)
            assertEquals("饮品", bill.category)
        }
    }

    @Test
    fun playerNamesWinOverPaymentLabelsWithoutConsumingThePrice() {
        for ((text, game) in mapOf(
            "明朝花了十三" to "鸣潮", "游戏明朝充值13" to "鸣潮", "明潮月卡十三元" to "鸣潮", "给明朝充13" to "鸣潮",
            "给鸣潮买通行证13" to "鸣潮", "WuWa月卡13" to "鸣潮", "星铁充值13" to "星穹铁道",
            "崩铁月卡13" to "星穹铁道", "游戏王者皮肤13" to "王者荣耀", "王者万象棋13" to "王者万象棋",
            "瓦皮肤13" to "无畏契约", "铲铲通行证13" to "金铲铲之战", "燕云十六声月卡13" to "燕云十六声",
            "绝区零花了13" to "绝区零", "三角洲行动充值13" to "三角洲行动", "崩坏3月卡13" to "崩坏3",
            "重返未来1999月卡13" to "重返未来1999", "蛋仔充值13" to "蛋仔派对",
        )) {
            val row = parse(text)
            assertEquals(text, 1300L, row.amount)
            assertEquals(text, "游戏", row.category)
            assertEquals(text, game, row.sub)
            assertFalse('\uFFFC' in row.note)
        }
        val explicit = parse("微信游戏明朝月卡花了十三，备注明朝那些事")
        assertEquals("鸣潮", explicit.sub)
        assertEquals("微信支付", explicit.from)
        assertEquals("明朝那些事", explicit.note)
        assertEquals("鸣潮月卡", parse("明朝月卡30").note)
        assertFalse(empty.raw.has("myGames"))
        assertTrue(empty.rows.isEmpty())
    }

    @Test
    fun ambiguousGameWordsRequireContext() {
        for (text in listOf("明朝历史书花了13", "买瓦片花了13", "吃鸡蛋花了13", "买农药花了13", "咖啡13备注鸣潮")) {
            val row = parse(text)
            assertEquals(text, 1300L, row.amount)
            assertNotEquals(text, "游戏", row.category)
        }
        for (text in listOf("崩坏3", "三角洲行动", "明朝30，星铁18"))
            assertNull(text, voiceDraft(text, empty, library, ref))
        val both = parse("鸣潮和星铁充值13")
        assertEquals("游戏", both.category)
        assertEquals("", both.sub)
    }

    @Test
    fun foreignCaptureKeepsTheOriginalAndConvertsExactlyOnce() {
        val rate = requireNotNull(Rate.parse("7.25"))
        val usd = CaptureUnit("USD", rate)
        for (phrase in listOf("花了十三", "咖啡13美元", "咖啡USD 13", "原价20美元，实付13美元")) {
            val draft = requireNotNull(voiceDraft(phrase, empty, library, ref, usd)) { phrase }
            assertEquals(1300L, draft.original)
            assertEquals("USD", draft.currency)
            assertEquals(rate, draft.rate)
            assertEquals(9425L, draft.priced(draft.original, 0, 0, draft.currency, draft.rate).amount)
        }
        val ocr = requireNotNull(ocrDraft("实付金额：$12.38", empty, library, ref, usd))
        assertEquals(1238L, ocr.original)
        assertEquals("USD", ocr.currency)
        assertEquals(rate, ocr.rate)
        assertNull(ocrDraft("实付金额：￥12.38", empty, library, ref, usd))
        assertNull(voiceDraft("花了十三欧元", empty, library, ref, usd))
        val pending = requireNotNull(voiceDraft("花了十三", empty, library, ref, CaptureUnit("USD")))
        assertNull(pending.rate)
        assertTrue(runCatching { pending.priced(pending.original, 0, 0, pending.currency, null) }.isFailure)
        assertTrue(empty.rows.isEmpty())
    }

    @Test
    fun cleanPaymentNamesAndRespectCardType() {
        val cards =
            Book(
                newBook()
                    .put(
                        "wallet",
                        json(
                            "旅行信用卡" to json("issuer" to "招商银行", "type" to 2),
                            "日用卡" to json("issuer" to "招商银行", "type" to 1),
                        ),
                    )
            )
        for (alias in listOf("招商储存卡", "招商储蓄卡", "招商银行储蓄卡", "招行借记卡")) {
            val text = alias + "￥12.38买的咖啡"
            val bill = parse(text)
            assertEquals(1238L, bill.amount)
            assertEquals("招商银行", bill.from)
            assertEquals("咖啡", bill.note)
            assertEquals("日用卡", parse(text, cards).from)
        }
        assertEquals("旅行信用卡", parse("用招商信用卡花了13买咖啡", cards).from)
        val wx = parse("微信花了十三买咖啡")
        assertEquals("微信支付", wx.from)
        assertEquals("咖啡", wx.note)
        assertEquals(1300L, wx.amount)
        assertTrue(empty.accounts.isEmpty())
    }

    @Test
    fun preserveQuantitiesTimesAndExplicitNotes() {
        val yesterday = parse("昨天中午12:38买咖啡花了13")
        assertEquals("2025-12-31 12:38:00", yesterday.date)
        assertEquals("咖啡", yesterday.note)
        assertEquals(1300L, yesterday.amount)
        assertEquals("2025-12-31 20:30:00", parse("昨晚八点半买日用品消费了16块").date)
        assertEquals("给小李买了两杯冰拿铁", parse("给小李买了两杯冰拿铁花了十三").note)
        assertEquals("两杯咖啡", parse("花了13买两杯咖啡").note)
        assertEquals("13杯咖啡", parse("花了13买13杯咖啡").note)
        for (prefix in listOf("备注，", "备注是", "备注：", "备注写成", "备 注 改成 ")) {
            val row = parse("花了13买咖啡，" + prefix + "客户招待，A 组 12:38")
            assertEquals("客户招待，A 组 12:38", row.note)
            assertEquals("饮品", row.category)
        }
        val note = parse("微信买咖啡花了十三，备注给小李，支付宝实付20元")
        assertEquals("给小李，支付宝实付20元", note.note)
        assertEquals("微信支付", note.from)
        assertEquals(1300L, note.amount)
        assertEquals("咖啡", parse("咖啡十三，备注：").note)
    }

    @Test
    fun onlyOneExplicitPriceCanResolveMultipleAmounts() {
        for (text in listOf("咖啡原价十五实付十三", "咖啡实付13，原价15", "咖啡15元，改成十三")) {
            val row = parse(text)
            assertEquals(text, 1300L, row.amount)
            assertEquals(text, "咖啡", row.note)
        }
        for (text in listOf("花了十三，不对，改成十二点三八", "花了13，改成：￥12.38", "13元，实付12:38")) {
            val row = parse(text)
            assertEquals(text, 1238L, row.amount)
            assertEquals(text, "2026-01-01 09:30:20", row.date)
            assertEquals(text, "", row.note)
        }
        for (text in listOf(
            "咖啡12，面包15，总共27", "原价十五合计十三", "花了13一共15", "十五，实际支付十三",
            "花了十三，不对，十二点三八", "花了十三，改为十二点三八", "十三还是十二点三八",
            "花了13 12.38", "花了13，12:38", "花了13改成", "实付12，实付15", "花了13，128", "咖啡十二面包十五",
            "改成十三，改成十五", "实付十三，改成十五", "咖啡12，面包15，备注实付27",
        )) {
            assertNull(text, voiceDraft(text, empty, library, ref))
        }
        assertTrue(empty.rows.isEmpty())
        assertTrue(empty.accounts.isEmpty())
    }

    @Test
    fun ambiguousOrNonMonetaryNumbersNeverBecomePayments() {
        for (text in
            listOf(
                "2026-01-01",
                "12月28日",
                "昨天中午12:38",
                "昨晚八点半",
                "下午三点",
                "两份咖啡",
                "咖啡2杯",
                "银行卡尾号1234",
                "订单号987654",
                "咖啡12，面包15",
                "花了十三，十二点三八",
                "花了12.385",
                "十二点三八五",
                "付款失败13元",
                "花了20美元",
                "花了13欧元",
                "0元",
                "三万万",
            )) {
            assertNull(text, voiceDraft(text, empty, library, ref))
        }
        assertEquals(1300L, parse("原价十五实付十三").amount)
        assertTrue(empty.rows.isEmpty())
    }
}
