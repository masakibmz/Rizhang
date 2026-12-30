package app.shizhang.pocketledger

import org.junit.Assert.*
import org.junit.Test

class DesignTokensTest {
    @Test
    fun semanticPaletteAndElevation() {
        val book = Book(newBook())
        for (dark in listOf(false, true)) {
            val c = Palette(dark, book)
            val expected = if (dark) listOf(0x101216, 0x1e2128, 0x15181e, 0x292d35, 0xeff3fa,
                0xb4c1d4, 0xd1dcf0, 0xf5f8ff, 0x080d17, 0x242b38, 0x353f51, 0x60dfb1, 0xff929a)
            else listOf(0xf4f5f8, 0xffffff, 0xf2f3f7, 0xffffff, 0x182033,
                0x566176, 0x33425b, 0xffffff, 0x0f1729, 0xfffef9, 0xe0e6ef, 0x056845, 0xb92d40)
            assertEquals(expected.map(::rgb), listOf(c.canvas, c.card, c.sheet, c.floating, c.ink,
                c.muted, c.rule, c.inverse, c.scrim, c.receipt, c.functionKey, c.income, c.expense))
            assertEquals(c.floating, Palette(dark, book, elevated = true).paper)
            assertEquals(c.card, c.paper)
            assertEquals(if (dark) .14f else .07f, c.line.alpha, .002f)
            assertEquals(if (dark) .17f else .09f, c.soft.alpha, .002f)
            val ratio = if (dark) .012f else .010f
            assertEquals(c.canvas.red + (c.tint.red - c.canvas.red) * ratio, c.bg.red, .002f)
            assertEquals(c.canvas.blue + (c.tint.blue - c.canvas.blue) * ratio, c.bg.blue, .002f)
        }
        assertEquals(16f, Design.inset.value, 0f)
        assertEquals(69f, Design.record.value, 0f)
        assertEquals(.5f, Design.stroke.value, 0f)
        assertEquals(22, Design.card)
        assertEquals(28, Design.sheet)
    }

    @Test
    fun pressPoseRespectsMotionAndColorScheme() {
        assertEquals(.045f, PressStyle.Row.pose(true, false, true).overlay, 0f)
        assertEquals(.070f, PressStyle.Row.pose(true, true, false).overlay, 0f)
        assertEquals(140, PressStyle.Row.releaseMs)
        for (style in listOf(PressStyle.Key, PressStyle.Glass)) {
            assertEquals(220, style.releaseMs)
            assertEquals(PressPose(0f, .975f, .88f), style.pose(true, false, true))
            assertEquals(PressPose(0f, 1f, .88f), style.pose(true, true, false))
            assertEquals(PressPose(), style.pose(false, false, true))
        }
    }
}
