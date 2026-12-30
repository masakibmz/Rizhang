package app.shizhang.pocketledger

import java.time.LocalDate
import java.time.YearMonth
import org.json.JSONArray
import org.json.JSONObject
import org.junit.Assert.*
import org.junit.Test

class ReportLayoutTest {
    @Test fun monthToolsAndRankColumns() {
        val phone = ReportLayout(390.0)
        assertEquals(108.0, phone.segment, 0.0)
        assertEquals(342.0, phone.plotWidth, 0.0)
        assertEquals(276.9, phone.plotHeight, 1e-8)
        assertEquals(328.9, phone.cardHeight, 1e-8)
        assertEquals(222.0, phone.nav, 0.0)
        assertEquals(104.0, ReportLayout(320.0).segment, 0.0)
        assertEquals(300.0, ReportLayout(430.0).plotHeight, 0.0)
        val row = RankColumns(326f)
        assertEquals(128f, row.price, 0f)
        assertEquals(257f, row.percent, 0f)
        assertEquals(197f, row.track, 0f)
        assertEquals(106.08f, detailTitleWidth(358f, 300f, 500f), .001f)
    }

    @Test fun sixMonthWindowSlidesOnlyOutsideTheVisibleColumns() {
        val end = YearMonth.of(2026, 3)
        val first = end.minusMonths(5)
        assertEquals(end, reportEnd(first, end, false))
        assertEquals(first, reportEnd(first, end, false, reset = true))
        assertEquals(first.minusMonths(1), reportEnd(first.minusMonths(1), end, false))
        assertEquals(first.withMonth(12), reportEnd(first, end, true))
        val cache = ReportCache(Book(JSONObject()), JSONObject(), false)
        val before = cache.window(end, false)
        val after = cache.window(end.plusMonths(1), false)
        for (i in 0..4) assertSame(before.months[i + 1], after.months[i])
    }

    @Test fun signedAmountsAndCompactLabels() {
        assertEquals("—", shortBar(0, false, false))
        assertEquals("-0.01", shortBar(-1, true, false))
        assertEquals("10.5", shortBar(1050, true, false))
        assertEquals("10.50", shortBar(1050, false, false))
        assertEquals("1.0万", shortBar(1000000, true, false))
        assertEquals("1.0亿", shortBar(10000000000, false, false))
    }

    @Test fun worthCoverageAndAdjustmentsStartOnTheirOwnDay() {
        val day = LocalDate.of(2026, 6, 4)
        val rows = JSONArray().put(Bill(from = "A", amount = 100, date = "2026-06-02 10:00:00").toJson())
        val events = JSONArray().put(json("account" to "B", "known" to false, "date" to "2026-06-03"))
            .put(json("account" to "A", "known" to true, "date" to "2026-06-03", "delta" to 50))
        val b = Book(json("balances" to json("A" to 1000, "B" to 200, "C" to 800),
            "wallet" to json("A" to json("worthSince" to "2026-06-01")),
            "worthExcluded" to JSONArray().put("C"), "adjustments" to events, "rows" to rows))
        val series = b.worthHistory("", day)
        assertEquals(1, series.excluded)
        assertEquals(listOf(1, 1, 2, 2), series.points.map { it.coverage })
        assertEquals(listOf(950L, 850L, 1100L, 1100L), series.points.map { it.value })
        assertEquals(800L, b.worthHistory("C", day).points.single().value)
    }

    @Test fun pushingTrendAndListKeepsReportStackIndependent() {
        val nav = NavigationStack()
        nav.select(RizhangTab.Report)
        val page = Route("trend", "2026-06")
        nav.open(page)
        assertTrue(page.pushed)
        assertNull(page.host)
        assertTrue(nav.sheets.active.isEmpty())
        nav.open(Route("list"))
        assertEquals(2, nav.current.active.size)
        nav.select(RizhangTab.Wallet)
        assertTrue(nav.current.active.isEmpty())
        nav.select(RizhangTab.Report)
        assertSame(page, nav.current.active.first())
    }
}
