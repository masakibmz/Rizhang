package app.shizhang.pocketledger

import android.content.SharedPreferences
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Rect
import java.lang.reflect.Proxy
import java.time.LocalDate
import org.junit.Assert.*
import org.junit.Test

class LedgerFlightTest {
    @Test fun anchorUsesRealIconBandOrDateCenterAcrossDensities() {
        val short = calendarRows(210f, 40f, 6, both = true, icons = true)
        assertTrue(short.scroll)
        assertEquals(70f, short.height, 0f)
        assertEquals(28.5f, short.calendarIconY, .001f)
        val tall = calendarRows(484f, 45f, 5, both = false, icons = true)
        assertFalse(tall.scroll)
        assertEquals(47.5f, tall.calendarIconY, .001f)
        val plain = calendarRows(324f, 40f, 6, both = true, icons = false)
        assertEquals(plain.numberY + plain.number / 2f, plain.calendarIconY, .001f)
        assertTrue(plain.calendarIconY < short.calendarIconY)
    }

    @Test fun cancelledPinchRestoresBothScrollPositionsAndLayerState() {
        val flight = DayFlight(1)
        flight.gridScroll.dispatchRawDelta(75f)
        flight.lines.requestScrollToItem(3, 16)
        flight.begin(1)
        flight.focus = LocalDate.of(2026, 1, 12)
        flight.pinching = true
        flight.target = Offset(55f, 17f)
        flight.q = .68f
        flight.gridScroll.dispatchRawDelta(32f)
        flight.lines.requestScrollToItem(7, 42)
        flight.begin(1)
        flight.finish(1)
        assertEquals(75, flight.gridScroll.value)
        assertEquals(3, flight.lines.firstVisibleItemIndex)
        assertEquals(16, flight.lines.firstVisibleItemScrollOffset)
        assertEquals(1f, flight.q, 0f)
        assertFalse(flight.active)
        assertNull(flight.focus)
        assertEquals(Offset.Zero, flight.target)
        flight.begin(1)
        flight.gridScroll.dispatchRawDelta(10f)
        flight.finish(0)
        assertEquals(85, flight.gridScroll.value)
        assertEquals(0f, flight.q, 0f)
        val coords = Proxy.newProxyInstance(javaClass.classLoader,
            arrayOf(androidx.compose.ui.layout.LayoutCoordinates::class.java)) { _, method, _ ->
            when (method.name) {
                "isAttached" -> false
                "hashCode" -> 1
                else -> error(method.name)
            }
        } as androidx.compose.ui.layout.LayoutCoordinates
        flight.cells[LocalDate.of(2026, 1, 12)] = CalendarCell(coords, 42f, null)
        flight.icons["test"] = Bill() to coords
        flight.dispose(0)
        assertTrue(flight.cells.isEmpty() && flight.icons.isEmpty())
    }

    @Test fun blendUsesBothFormatsAndInterruptionsReleaseOnlyTheirOwnRow() {
        assertEquals(0f, amountMix(.16f), 0f)
        assertEquals(.5f, amountMix(.315f), .0001f)
        assertEquals(1f, amountMix(.47f), .0001f)
        assertEquals(1f, amountMix(1f), 0f)
        assertTrue(recordInFlight(.5f, false, false))
        assertFalse(recordInFlight(.5f, true, false))
        assertFalse(recordInFlight(.5f, false, true))
        assertFalse(recordInFlight(1f, false, false))
        val anchor = RecordAnchors()
        val first = RecordSource(anchor, List(3) { Rect.Zero })
        val a = Route("detail", "row", first)
        anchor.owner = a
        first.recorded = 7
        first.release(a)
        assertEquals(0, first.recorded)
        assertNull(anchor.owner)
        assertFalse(first.flying(a))
        val b = Route("detail", "row", RecordSource(anchor, first.start))
        anchor.owner = b
        first.release(a)
        assertSame(b, anchor.owner)
    }

    @Test fun returnGestureReversesOnlyAnUnfinishedFlight() {
        val source = RecordSource(RecordAnchors(), List(3) { Rect.Zero })
        val page = Route("detail", "row", source)
        page.progress = .4f
        page.beginTracking(false)
        assertFalse(page.recordReturning)
        page.restoreFrame()
        page.beginTracking(true)
        assertTrue(page.recordReturning)
        page.progress = .9f
        assertTrue(page.release(0f, 400f, 1f))
        assertFalse(page.release(-400f, 400f, 1f))
        page.restoreFrame()
        assertFalse(page.horizontal)
        assertFalse(page.recordReturning)
        assertEquals(1f, page.progress, 0f)
    }

    @Test fun displayModeIsDeviceScopedAndDoesNotPublishABook() {
        val prefs = mutableMapOf<String, Any>()
        val editor = Proxy.newProxyInstance(javaClass.classLoader,
            arrayOf(SharedPreferences.Editor::class.java)) { self, method, args ->
            when (method.name) {
                "putInt", "putBoolean" -> { prefs[args[0] as String] = args[1]; self }
                "apply" -> null
                else -> error(method.name)
            }
        }
        val device = Proxy.newProxyInstance(javaClass.classLoader,
            arrayOf(SharedPreferences::class.java)) { _, method, args ->
            when (method.name) {
                "getInt", "getBoolean" -> prefs[args[0]] ?: args[1]
                "edit" -> editor
                else -> error(method.name)
            }
        } as SharedPreferences
        val before = CalendarDisplay(device)
        assertEquals(0, before.mode)
        assertFalse(before.icons)
        before.select(2, true)
        before.select(9)
        val again = CalendarDisplay(device)
        assertEquals(2, again.mode)
        assertTrue(again.icons)
        assertEquals(setOf("RZCalendarAmounts", "RZCalendarIcons"), prefs.keys)
        again.select(showIcons = false)
        assertEquals(2, CalendarDisplay(device).mode)
        assertFalse(CalendarDisplay(device).icons)
    }

    @Test fun noteSpaceAndSettingsNavigation() {
        assertEquals("早餐 咖啡 牛奶", recordNote("  早餐\t 咖啡\n牛奶  "))
        assertEquals(47f, accountWidth(100f, 90f, 200f), .001f)
        assertEquals(90f, accountWidth(100f, 90f, 10f), .001f)
        val nav = NavigationStack()
        nav.select(RizhangTab.Settings)
        for (name in listOf("books", "appearance", "categorySettings", "manageCategories",
            "trash", "exchange", "widgets")) {
            val page = Route(name)
            nav.open(page)
            assertSame(page, nav.current.active.single())
            assertTrue(page.pushed && nav.sheets.layers.isEmpty())
            nav.pop()
            nav.finish(page)
        }
    }
}
