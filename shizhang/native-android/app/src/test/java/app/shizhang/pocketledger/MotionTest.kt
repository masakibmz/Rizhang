package app.shizhang.pocketledger

import org.junit.Assert.*
import org.junit.Test

class MotionTest {
    @Test
    fun tokensAndModes() {
        assertEquals(
            listOf(160, 140, 260, 340, 360, 220),
            listOf(
                Motion.tap,
                Motion.fade,
                Motion.settle,
                Motion.expand,
                Motion.period,
                Motion.focus,
            ),
        )
        assertEquals(120, Movement.Reduced.ms(500))
        assertEquals(0, Movement.Off.ms(360))
        assertEquals(58f, Design.form.value, 0f)
    }

    @Test
    fun continuousTravelAndReturn() {
        for (width in 320..440) {
            assertTrue(shouldDismiss(.5f, 0f, width.toFloat(), false))
            assertTrue(shouldDismiss(.84f, 900f, width.toFloat(), true))
            assertFalse(shouldDismiss(.5f, -410f, width.toFloat(), false))
            assertFalse(shouldDismiss(.98f, 900f, width.toFloat(), true))
        }
        for (hz in listOf(60, 90, 120)) for (slope in 0..3) {
            val samples = (0..hz).map { glideAt(it.toFloat() / hz, slope.toFloat()) }
            assertTrue(samples.zipWithNext().all { it.first <= it.second })
            assertEquals(1f, samples.last(), 0f)
        }
    }
}
