package app.shizhang.pocketledger

import androidx.compose.ui.geometry.Rect
import org.junit.Assert.*
import org.junit.Test

class RecordFlightTest {
    @Test
    fun measuredPriceLandsWithoutChangingBaseline() {
        // Report row and the final amount at 360dp, plus large-font and narrow-width variants.
        val start = Rect(515f, 1227f, 644f, 1267f)
        for (goal in
            listOf(
                Rect(226f, 512f, 494f, 597f),
                Rect(97f, 552f, 623f, 695f),
                Rect(36f, 484f, 604f, 529f),
            )) {
            val ratio = recordScale(start, goal, 2)
            val origin = recordOrigin(start, goal, 2, ratio)
            assertEquals(start.right, origin.x + goal.width * ratio / 2, .001f)
            assertEquals(start.height, goal.height * ratio, .001f)
            var y = origin.y
            for (step in 0..100) {
                val p = step / 100f
                val at = elementCenter(origin, goal.center, p, 2, 2f)
                assertTrue(at.y <= y)
                assertTrue(
                    fieldsOffset(origin.y, goal.center.y, p, 2f) + goal.center.y >= at.y - .001f
                )
                y = at.y
            }
            assertEquals(goal.center.y, y, .001f)
            assertEquals(0f, fieldsOffset(origin.y, goal.center.y, 1f, 2f), .001f)
        }
    }

    @Test
    fun captionAndIconFitTheSourceAndReturnToTheMeasuredCenter() {
        val source = Rect(184f, 1203f, 249f, 1249f)
        val end = Rect(324f, 452f, 396f, 504f)
        for (index in 0..1) {
            val ratio = recordScale(source, end, index)
            assertTrue(end.width * ratio <= source.width + .001f)
            assertTrue(end.height * ratio <= source.height + .001f)
            val at = recordOrigin(source, end, index, ratio)
            assertEquals(source.center, at)
            assertEquals(end.center.y, elementCenter(at, end.center, 1f, index, 3f).y, .001f)
            assertEquals(source.center.y, elementCenter(at, end.center, 0f, index, 3f).y, .001f)
        }
    }
}
