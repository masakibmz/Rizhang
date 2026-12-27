package app.shizhang.pocketledger

import java.time.LocalDate
import java.time.LocalTime
import java.time.YearMonth
import org.junit.Assert.*
import org.junit.Test

class DateTimeSheetsTest {
    @Test
    fun everyCalendarDayHasExactlyOneSlot() {
        for (year in 1900..2100) for (month in 1..12) {
            val ym = YearMonth.of(year, month)
            val grid = dateGrid(ym)
            assertTrue(grid.size in listOf(28, 35, 42))
            assertEquals((1..ym.lengthOfMonth()).map { ym.atDay(it) }, grid.filterNotNull())
            grid.forEachIndexed { index, date ->
                if (date != null) assertEquals(date.dayOfWeek.value - 1, index % 7)
            }
        }
        assertEquals(29, YearMonth.of(2024, 2).dayClamped(31).dayOfMonth)
        assertEquals(28, YearMonth.of(2025, 2).dayClamped(31).dayOfMonth)
    }

    @Test
    fun originalSecondsSurviveDateChangeCancelAndSameMinute() {
        val prior = "2024-02-29 09:05:47"
        assertEquals(prior, pickedTimestamp(prior))
        assertEquals(prior, pickedTimestamp(prior, time = LocalTime.of(9, 5)))
        assertEquals("2025-01-01 09:05:47", pickedTimestamp(prior, LocalDate.of(2025, 1, 1)))
        assertEquals("2024-02-29 00:00:00", pickedTimestamp(prior, time = LocalTime.MIDNIGHT))
        assertEquals("2024-02-29 23:59:00", pickedTimestamp(prior, time = LocalTime.of(23, 59, 52)))
    }
}
