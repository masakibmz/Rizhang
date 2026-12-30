package app.shizhang.pocketledger

import java.time.YearMonth
import org.json.JSONArray
import org.json.JSONObject
import org.junit.Assert.*
import org.junit.Test

class ReportGraphTest {
    private val lib = JSONObject().put("dialOrder", JSONObject().put("甲", 0).put("乙", 1).put("丙", 2))
        .put("dialPalette", JSONArray(listOf(0x222222, 0x334455, 0x445566)))
    private fun bill(key: String, value: Long, date: String = "2026-04-01", sub: String = "") =
        Bill(category = key, amount = kotlin.math.abs(value), type = if (value < 0) "退款" else "支出",
            date = "$date 12:00:00", sub = sub)
    private fun data(vararg rows: Bill) = ReportData(rows.toList(), false, lib)
    private val summary = data(bill("甲", 200), bill("乙", 795), bill("丙", 5))
    private fun target(key: String, base: ReportData = summary, hidden: Boolean = false): ReportTarget {
        val cols = List(6) { ReportBar(if (it == 2) data(bill("甲", -150)) else base, key) }
        return ReportTarget(base, cols, 5, key, 1500, hidden)
    }

    @Test fun dialOrderNegativeBarsAndHitRegions() {
        assertEquals("乙", summary.ranking.first().name)
        assertEquals("甲", summary.ring.first().name)
        val graph = ReportMotion(348.0, 280.0, target(""), false)
        assertEquals("甲", graph.sectorAt(174.0, 38.0, 70.0))
        assertEquals("乙", graph.sectorAt(276.0, 140.0, 70.0))
        assertNull(graph.sectorAt(174.0, 90.0, 70.0))
        assertEquals("甲", graph.sectorAt(174.0, 90.0, 48.0))
        assertNull(graph.sectorAt(174.0, -1.0, 48.0))
        val last = graph.frames.last()
        assertNull(graph.barPartAt(last.x - last.width * .51, last.y + 1))
        assertEquals("丙", graph.barPartAt(last.x, last.y + .01))
        assertEquals("甲", graph.barPartAt(last.x, last.y + last.height - 1))
        val refund = data(bill("甲", -120), bill("乙", 10), bill("丙", -30))
        val bar = ReportBar(refund, "")
        assertEquals(-140L, bar.amount)
        assertEquals(.8, bar.share("甲"), 1e-12)
        assertEquals(0.0, bar.share("乙"), 0.0)
        assertEquals(0, graph.column(-99.0))
        assertEquals(5, graph.column(999.0))
    }

    @Test fun interruptedFocusKeepsAllRenderedChannels() {
        val graph = ReportMotion(342.0, 280.0, target(""), false)
        graph.redirect(target("甲"), false, true, 0)
        graph.tick(110_000_000)
        val f = focusEase(.5)
        assertEquals(.753125, f, 1e-10)
        assertEquals(f, graph.pieces.first().lift.value, 1e-9)
        assertEquals(1 - .62 * f, graph.pieces[1].opacity.value, 1e-9)
        assertEquals(1 - .4 * f, graph.pieces[2].opacity.value, 1e-9)
        assertEquals(398L, graph.amount(0))
        assertEquals(500L, graph.amount(4))
        fun snapshot() = graph.pieces.flatMap { listOf(it.weight.value, it.lift.value, it.opacity.value) } +
            graph.frames.flatMap { listOf(it.y, it.height) } + graph.zero.value + (0..4).map { graph.amount(it).toDouble() }
        val first = snapshot()
        graph.redirect(target("乙"), false, true, 110_000_000)
        assertEquals(first, snapshot())
        graph.tick(160_000_000)
        val second = snapshot()
        val changed = data(bill("甲", 100), bill("丙", 200))
        graph.redirect(target("乙", changed), false, true, 160_000_000)
        assertEquals(second, snapshot())
        graph.tick(340_000_000)
        assertEquals(1 - f, graph.pieces[1].weight.value / .795, 1e-9)
        graph.tick(520_000_000)
        assertEquals(0L, graph.amount(0))
        assertEquals(300L, graph.amount(1))
        assertEquals(1200L, graph.amount(4))
        assertEquals(listOf("甲", "丙"), graph.pieces.map { it.key })
        assertFalse(graph.running)
    }

    @Test fun annualPanRetainsYearAndRebindsOnReversal() {
        val year = data(bill("甲", 80), bill("乙", 70), bill("乙", -70))
        val months = List(12) { ReportBar(if (it == 4) data(bill("乙", 70)) else year, "") }
        fun at(i: Int) = ReportTarget(year, months, i, "", 0, false)
        val graph = ReportMotion(342.0, 280.0, at(0), true)
        graph.redirect(at(4), true, true, 1000)
        assertEquals(80L, graph.amount(0))
        assertFalse(graph.running)
        graph.redirect(graph.target, false, true, 1000)
        graph.tick(250_001_000)
        val extra = graph.pieces.single { it.key == "乙" }
        assertEquals(1.0, extra.column, 0.0)
        assertTrue(extra.to > extra.from)
        val p = graph.clock.position
        graph.redirect(graph.target, true, true, 250_001_000)
        assertEquals(p, graph.clock.position, 0.0)
        assertTrue(graph.clock.velocity < 0)
        graph.tick(1_000_000_000)
        assertEquals(1.0, graph.clock.position, 0.0)
    }

    @Test fun cancelledSelectionRestoresPeriodFocusAndAnnualCursor() {
        for (annual in listOf(true, false)) {
            val origin = ReportSelection(YearMonth.of(2026, 6), "甲")
            val pan = ReportPan(origin)
            for (i in 1..5) pan.current = pan.current.column(origin.month.withMonth(i), annual, null)
            assertEquals(origin, pan.finish(true))
            assertEquals(5, pan.finish(false).month.monthValue)
            assertEquals("甲", pan.finish(false).focus)
            pan.current = pan.current.copy(focus = "乙")
            assertEquals(origin, pan.finish(true))
            val none = origin.copy(focus = "")
            assertEquals(if (annual) "" else "乙", none.column(origin.month.minusMonths(1), annual, "乙").focus)
        }
    }

    @Test fun privacyEndsOnReleaseOrLeavingAndCannotOverrideHiddenCard() {
        val privacy = WorthPrivacy(true, false)
        assertTrue(privacy.masked)
        assertFalse(privacy.press(true).masked)
        assertTrue(privacy.press(true).release().masked)
        assertTrue(privacy.press(true).press(false).masked)
        assertTrue(WorthPrivacy(true, true).press(true).masked)
        assertTrue(WorthPrivacy(false, true).press(true).masked)
        assertFalse(WorthPrivacy(false, false).release().masked)
        val graph = ReportMotion(342.0, 280.0, target(""), false)
        graph.redirect(target("甲", hidden = true), false, true, 1)
        for (i in 0..4) assertEquals(0L, graph.amount(i))
        assertEquals("•••", shortBar(123, true, true))
    }

    @Test fun trendDistinguishesAllChildrenFromNoChild() {
        val history = TrendIndex(listOf(bill("甲", 200), bill("甲", -100, sub = "外卖"),
            bill("乙", 12, "2025-01-01")), false)
        assertEquals(listOf("2026", "2025"), history.years)
        assertEquals(100L, history.series("甲", null)?.total?.amount)
        assertEquals(200L, history.series("甲", "")?.total?.amount)
        assertEquals(-100L, history.series("甲", "外卖")?.periods?.get("2026-04")?.amount)
    }

    @Test fun netWorthRangeRetainsPeaksAndSignedTicks() {
        val points = List(2000) { WorthPoint(it, when (it) { 100 -> -700L; 101 -> 1200L; else -> 300L }, 1) }
        val series = WorthSeries(points, 0, 0, false)
        val all = WorthRange(series, 0)
        assertTrue(all.indices.containsAll(listOf(100, 101, 1999)))
        assertTrue(all.indices.size < 800)
        assertEquals(listOf(-500L, 0L, 500L, 1000L), all.ticks.map { it.first })
        assertEquals(1910, WorthRange(series, 90).first)
        assertEquals("¥1.01", worthAxis(101, 101).single().second)
        assertEquals(2, worthAxis(Long.MAX_VALUE - 1, Long.MAX_VALUE).size)
    }
}
