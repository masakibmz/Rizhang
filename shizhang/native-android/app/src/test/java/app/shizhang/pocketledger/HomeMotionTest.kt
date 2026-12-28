package app.shizhang.pocketledger

import androidx.compose.ui.geometry.Offset
import kotlin.math.*
import org.junit.Assert.*
import org.junit.Test

class HomeMotionTest {
    @Test
    fun onlyANormalLaunchOpensTheDefaultEditor() {
        assertEquals("entry", launchRoute(null, launcher = true, entryOnLaunch = true))
        assertNull(launchRoute(null, launcher = true, entryOnLaunch = false))
        assertNull(launchRoute(null, launcher = false, entryOnLaunch = true))
        assertNull(launchRoute("shizhang://entry?amount=5", true, true))
        for (name in listOf("entry", "ocr", "voice")) {
            assertEquals(name, launchRoute("shizhang://$name/", true, true))
            assertEquals(name, launchRoute("shizhang://$name", false, false))
        }
    }

    @Test
    fun receiptFeedbackOnlyAtTheLastFrameOfAChangedSelection() {
        for (hz in listOf(60, 90, 120)) for (target in listOf(0, 1, 5, 12)) {
            val glide = ReelGlide(7f, target * 84f, 1600f, 84f)
            var pending = target != 0
            var pulses = 0
            for (frame in 0..hz) {
                val t = (frame / (hz * glide.time)).coerceAtMost(1f)
                val pos = mix(7f / 84, target.toFloat(), glideAt(t, glide.slope))
                if (pending && glide.landed(t, target - pos)) {
                    assertTrue(abs(target - pos) <= .01f)
                    pending = false
                    pulses++
                }
            }
            assertEquals(if (target == 0) 0 else 1, pulses)
        }
    }

    @Test
    fun wheelStopsAndReverses() {
        for (hz in listOf(60, 90, 120)) for (n in listOf(1, 2, 7, 60, 500, 12000)) {
            val drag = ReelDrag(84f, n, 0f, true)
            repeat(hz) { drag.move(-200f / hz, 1000L + it * 1000L / hz) }
            assertTrue(abs(drag.offset) < 12)
            if (n > 1) {
                val last = drag.offset
                assertEquals(last + 2f, drag.move(2f, 2000L), .0001f)
            }
            drag.offset = drag.limit / 2
            assertTrue(abs(drag.target(9000f) - drag.offset / 84) <= 12.5f)
            assertEquals(0f, drag.release(2500), 0f)
        }
    }

    @Test
    fun pageAndFlight() {
        assertEquals(1, pageIntent(-15f, -800f, 390f))
        assertEquals(0, pageIntent(80f, -999f, 390f))
        assertEquals(1f, pinchProgress(0f, .5f, false), 0f)
        assertEquals(0f, pinchProgress(1f, 1.8f, true), 0f)
        for (i in 0..2) assertEquals(
            50f,
            elementCenter(Offset.Zero, Offset(50f, 20f), 1f, i, 1f).x,
            .001f,
        )
    }

    @Test
    fun calendar() {
        assertEquals("退5", calendarNumber(-500, false, false))
        assertEquals("+1.20", calendarNumber(120, true, false))
        assertEquals("•••", calendarNumber(-500, false, true))
        assertEquals(4, dateGrid(java.time.YearMonth.of(2021, 2)).size / 7)
        assertEquals(6, dateGrid(java.time.YearMonth.of(2026, 3)).size / 7)
    }
}
