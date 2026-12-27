package app.shizhang.pocketledger

import kotlin.math.ceil
import org.junit.Assert.*
import org.junit.Test

class AmountLayoutTest {
    @Test
    fun resizeThroughZeroHasNoInvalidOutline() {
        for (w in listOf(0f, 1f, 640f, 1440f, 0f, 720f)) for (h in listOf(0f, 1f, 280f, 0f, 320f)) {
            val n = receiptTeeth(w, h)
            if (w == 0f || h == 0f) assertEquals(0, n) else assertTrue(n in 26..56)
        }
        assertEquals(0, receiptTeeth(Float.NaN, 100f))
        assertEquals(0, receiptTeeth(100f, Float.POSITIVE_INFINITY))
    }

    @Test
    fun fullPrecisionAndMasking() {
        assertEquals("−¥158.00", money(-15800))
        assertEquals("¥0.01", money(1))
        assertEquals("9,999,999,999.99", money(MAX_MONEY, sign = false))
        assertEquals("¥19,999,999,999.98", money(MAX_MONEY * 2))
        assertEquals("¥ ••••", money(-MAX_MONEY, hidden = true))
        assertEquals("•••", compact(MAX_MONEY, true))
        assertEquals("1.0亿", compact(10_000_000_000L))
        assertEquals("-1.0万", compact(-1_000_000L))
    }

    @Test
    fun largestFittingSizeInOnePass() {
        for (width in listOf(32, 70, 100, 127, 156, 190, 320, 600)) for (density in
            listOf(1f, 2f, 2.625f, 3f, 4f)) for (fontScale in
            listOf(.85f, 1f, 1.15f, 1.3f, 1.5f, 2f)) for (chars in listOf(4, 8, 12, 19, 26)) {
            fun fits(sp: Float): Boolean {
                val px = sp * density * fontScale
                return ceil(px * .62f * chars) <= width * density &&
                    ceil(px * 1.25f) <= 50 * density
            }
            var probes = 0
            val result =
                fittingSize(42) {
                    probes++
                    fits(it)
                }
            assertTrue(fits(result))
            assertTrue(result == 42f || !fits(result + .125f))
            assertTrue(probes <= 10)
        }
    }

    @Test
    fun narrowThenWideRegainsOriginalSize() {
        assertEquals(13.25f, fittingSize(36) { it <= 13.3f }, 0f)
        assertEquals(36f, fittingSize(36) { it <= 42f }, 0f)
    }
}
