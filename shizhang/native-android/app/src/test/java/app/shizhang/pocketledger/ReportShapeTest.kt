package app.shizhang.pocketledger

import kotlin.math.*
import org.junit.Assert.*
import org.junit.Test

class ReportShapeTest {
    @Test fun rampEndAndReversal() {
        for (hz in listOf(60, 90, 120)) {
            val clock = ChartMotion(0.0)
            var frame = 0
            while (clock.position < 1 && frame < hz) {
                clock.advance(1.0, 1.0 / hz)
                frame++
                val p = clock.position
                val v = clock.velocity
                clock.advance(0.0, 0.0)
                assertEquals(p, clock.position, 0.0)
                assertEquals(v, clock.velocity, 0.0)
            }
            assertTrue(frame.toDouble() / hz in .53.. .56)
            assertEquals(0.0, clock.velocity, 0.0)
        }
        val clock = ChartMotion(0.0)
        clock.advance(1.0, .2)
        assertEquals(.35625, clock.position, 1e-12)
        clock.advance(0.0, .01)
        assertEquals(1.14, clock.velocity, 1e-12)
        assertEquals(.37145, clock.position, 1e-12)
        clock.advance(0.0, -.1)
        assertEquals(.37145, clock.position, 1e-12)
        clock.advance(0.0, 1.0)
        assertEquals(0.0, clock.position, 0.0)
    }

    @Test fun signedScaleAndSectorEnds() {
        val scale = BarScale(350.0, 176.0, 12, -100, 100)
        val pos = scale.bar(0, 100)
        val neg = scale.bar(11, -100)
        assertEquals(pos.y + pos.height, neg.y, .00001)
        assertEquals(3.0, scale.bar(0, 0).height, 0.0)
        assertEquals(5.0, scale.bar(0, -1).height, 0.0)
        assertEquals(350.0 / 12 * .61, scale.width, 1e-9)
        assertEquals(6.0, BarScale(350.0, 176.0, 6, -999999, 1).zero, 0.0)
        val band = Ribbon()
        band.project(350.0, 280.0, neg, 0.0)
        assertEquals(175.0, band.px(0.0, 22.0), 1e-9)
        assertEquals(16.0, band.py(0.0, 22.0), 1e-9)
        assertEquals(60.0, band.py(0.0, -22.0), 1e-9)
        val s = Sector()
        s.set(band, 0.0, .5, 1.0, 1.0)
        assertEquals(28.8, s.outer, 1e-9)
        assertEquals(-23.224, s.inner, 1e-9)
        assertEquals(.016 / CIRCLE, s.u, 1e-9)
        s.set(band, .1, .10000001, 0.0, 1.0)
        assertEquals(0.0, s.seam, 0.0)
        assertEquals(.1, s.u, 0.0)
        band.flat(20.0, 50.0, 34.0, 100.0)
        s.set(band, 0.0, 1.0, 0.0, 1.0)
        assertEquals(4.0, s.a, 0.0)
        assertEquals(9.0, s.b, 0.0)
        assertEquals(100.0, band.py(0.0, 0.0), 0.0)
        assertEquals(0.0, band.py(1.0, 0.0), 0.0)
    }

    @Test fun everyPercentFitsAndClearsAdjacentColumns() {
        val band = Ribbon()
        val sector = Sector()
        var guarded = 0
        for (n in listOf(6, 12)) for (width in listOf(272.0, 342.0, 382.0)) {
            val h = min(300.0, (width + 48) * .71)
            val scale = BarScale(width, h - 104, n, -80, 180)
            for (cursor in 0 until n) for (value in listOf(-80L, 0L, 1L, 180L)) {
                val bar = scale.bar(cursor, value)
                for (step in 0..100) {
                    val t = step / 100.0
                    band.project(width, h, bar, t)
                    assertTrue(band.length - band.edge * band.bend > 0)
                    for (i in 0..100) for (sign in -1..1 step 2) {
                        val x = band.px(i * .01, sign * band.edge)
                        val y = band.py(i * .01, sign * band.edge)
                        assertTrue(x >= band.left - 1e-7 && x <= band.right + 1e-7)
                        assertTrue(x in 0.0..width && y in 0.0..h)
                    }
                    for (span in listOf(.0000001, .005, .4, 1.0)) {
                        sector.set(band, 0.0, span, 1.0, h / 280)
                        assertTrue(sector.u < sector.v)
                        assertTrue(sector.u + sector.a / sector.inRate <= sector.v - sector.b / sector.inRate)
                    }
                    band.project(width, h, bar, phase(t, .015, .79))
                    for (j in 0 until n) if (j != cursor) {
                        val other = scale.bar(j, 5)
                        val gap = max(band.left - other.x, other.x - band.right) - other.width / 2
                        val rise = band.columnRise(t, j - cursor, n, false, other)
                        if (gap <= .035 * other.width) {
                            assertEquals(0.0, rise, 0.0)
                            if (t > .55) guarded++
                        }
                        if (step == 100) assertEquals(1.0, rise, 1e-9)
                    }
                }
            }
        }
        assertTrue(guarded > 0)
    }
}
