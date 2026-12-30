package app.shizhang.pocketledger

import org.junit.Assert.*
import org.junit.Test

class Wave5SavingsTest {
    @Test fun geometryIncludesTallConfirmAndShortWindow() {
        assertEquals(436, PartSheetHeight)
        val top = partKeyFrame(358f, 375f, 0)
        assertEquals(PartFrame(0f, 154, 85f, 46), top)
        val ok = partKeyFrame(358f, 375f, 11)
        val end = partKeyFrame(358f, 375f, 14)
        assertEquals(98, ok.height)
        assertEquals(358f, ok.x + ok.width, 0f)
        assertEquals(end.y + end.height, ok.y + ok.height)
        assertEquals(44, partKeyFrame(320f, 209f, 0).height)
        assertEquals(52, partKeyFrame(320f, 500f, 0).height)
    }

    @Test fun editingIsLocalUntilConfirmation() {
        val prior = PartDigits("12.34", true)
        assertEquals("12.3", prior.press("删除").digits)
        assertEquals("0.", prior.press(".").digits)
        assertEquals("3", prior.press("3").digits)
        assertEquals("¥ ••••", prior.display(true))
        assertEquals("¥12.34", prior.display(false))
        assertEquals(0L, prior.press("清空").amount)
        assertEquals("12.34", PartDigits("12.34").press("5").digits)
        assertEquals(1234L, prior.amount)
        assertNull(partProblem(0, 0, false, false, true))
        assertNotNull(partProblem(null, 100, true, false, false))
        assertNotNull(partProblem(MAX_MONEY + 1, Long.MAX_VALUE, true, false, false))
        assertNotNull(partProblem(1, 100, false, false, false))
        assertFalse(partProblem(500, 300, true, true, true)!!.contains("3"))
    }

    @Test fun replacingOneAllocationExcludesItsOldValue() {
        var b = Book(newBook().put("savingGoals", listOf(json("id" to "G", "name" to "旅行", "target" to 10000L)).array()))
        for (key in listOf("A", "B", "D")) b = Book(b.saveAccount(null, key, json("type" to if (key == "D") 5 else 1), 20000))
        val funds = mapOf("A" to 2000L, "B" to 7000L)
        val take = SavingMove(deposit = "D", take = true, physical = true)
        assertEquals(13000L, b.savingsLimit(take, "A", funds))
        assertEquals(18000L, b.savingsLimit(take, "B", funds))
        assertThrows(IllegalArgumentException::class.java) {
            b.moveSavings(take, funds + ("A" to 14000L), now())
        }
        val goal = SavingMove(goal = "G")
        assertEquals(3000L, b.savingsLimit(goal, "A", funds))
        val after = Book(b.moveSavings(goal, funds, now()))
        assertEquals(2000L, after.savingsLimit(goal.copy(take = true), "A", funds))
        assertThrows(IllegalArgumentException::class.java) {
            b.moveSavings(goal, funds, "2999-01-01 00:00:00")
        }
    }

    @Test fun leavingOrChangingAppearanceDiscardsTheIntermediateFrame() {
        val b = Book(newBook())
        val light = Palette(false, b)
        val event = SavingsChange(500, 1000, light)
        assertTrue(event.canAnimate(1000, light, true, true))
        assertFalse(event.canAnimate(1000, light, false, true))
        assertFalse(event.canAnimate(1000, light, true, false))
        assertFalse(event.canAnimate(1000, Palette(true, b), true, true))
        assertFalse(event.canAnimate(500, light, true, true))
    }

    @Test fun finalAmountAndRailAreSynchronized() {
        assertEquals(0L, savingsAmountAt(0, 800, 0.0))
        assertEquals(700L, savingsAmountAt(0, 800, 240.0))
        assertEquals(100L, savingsAmountAt(800, 0, 240.0))
        assertEquals(MAX_MONEY, savingsAmountAt(1, MAX_MONEY, 480.0))
        assertEquals(0L, savingsAmountAt(MAX_MONEY, 0, 650.0))
        assertEquals(.875f, savingsProgress(700, 800), .0001f)
        assertEquals(1f, savingsProgress(1000, 800), 0f)
        assertEquals(0f, savingsProgress(800, 0), 0f)
        assertEquals("已达成", savingsCaption(800, 800, false))
        assertEquals("已存金额", savingsCaption(700, 800, true))
    }
}
