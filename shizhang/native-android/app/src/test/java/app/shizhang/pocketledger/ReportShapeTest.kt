package app.shizhang.pocketledger

import org.junit.Assert.*
import org.junit.Test

class ReportShapeTest {
    @Test
    fun reversedClock() {
        for (hz in listOf(60, 90, 120)) {
            var clock = ChartMotion(0f)
            var n = 0
            while (clock.position < 1f && n < hz) {
                clock = clock.advance(1f, 1f / hz)
                n++
                val reversed = clock.advance(0f, 0f)
                if (clock.position != 1f) assertEquals(clock, reversed)
            }
            assertTrue(n.toFloat() / hz in 0.53f..0.56f)
        }
    }

    @Test
    fun signedBaselineAndRibbon() {
        val scale = BarScale(350f, 176f, 12, -100, 100)
        val pos = scale.bar(0, 100)
        val neg = scale.bar(11, -100)
        assertEquals(pos.y + pos.height, neg.y, .001f)
        for (frame in 0..100) {
            val band = Ribbon(350f, 280f, neg, frame * .01f)
            for (i in 0..100) for (v in listOf(band.edge, -band.edge)) {
                val p = band.point(i * .01f, v)
                assertTrue(p.x in 0f..350f && p.y in 0f..280f)
            }
        }
    }
}
