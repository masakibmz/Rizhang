package app.shizhang.pocketledger

import org.junit.Assert.*
import org.junit.Test

class ControlFeedbackTest {
    @Test
    fun volumeIsBoundedAndContinuous() {
        for (width in listOf(120f, 280f, 640f)) {
            for (step in 0..100) {
                val x = 14f + (width - 28f) * step / 100f
                assertEquals(step.toFloat(), volumeAt(x, width, 14f), .001f)
            }
            assertEquals(0f, volumeAt(-100f, width, 14f), 0f)
            assertEquals(100f, volumeAt(width + 300f, width, 14f), 0f)
        }
    }

    @Test
    fun compactActionsAndSearchableChoices() {
        fun options(count: Int) = Choice("选择", List(count) { it.toString() }) {}
        assertTrue(options(1).compact)
        assertTrue(options(8).compact)
        assertFalse(options(9).compact)
        assertFalse(options(240).compact)
    }
}
