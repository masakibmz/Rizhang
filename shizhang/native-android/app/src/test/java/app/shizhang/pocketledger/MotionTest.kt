package app.shizhang.pocketledger

import androidx.compose.animation.core.*
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.input.nestedscroll.NestedScrollSource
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
        assertEquals(52f, Design.form.value, 0f)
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

    @Test
    fun directionalIntentAndReversalAreStrict() {
        assertFalse(backIntent(-1000f, 0f))
        assertFalse(backIntent(135f, -100f))
        assertTrue(backIntent(136f, -100f))
        assertFalse(backIntent(900f, 1f, reserved = true))
        assertTrue(backIntent(900f, 1f, reserved = true, edge = true))
        assertFalse(shouldDismiss(.1f, -360f, 390f, true))
        assertTrue(shouldDismiss(.1f, -359f, 390f, true))
    }

    @Test
    fun takeoverAndCancelRestoreTransforms() {
        val page = Route("entry")
        page.progress = .73f
        page.beginTracking(true)
        assertTrue(page.release(900f, 450f, 1f))
        page.endTracking()
        val glide = pageGlide(.73f, page.releaseSpeed)
        assertEquals(2f, glide.speed(0f, .73f), .0001f)
        page.releaseSpeed = glide.speed(.25f, .73f)
        val speed = page.releaseSpeed
        page.beginTracking(true)
        assertEquals(speed, page.releaseSpeed, 0f)
        assertFalse(page.release(-400f, 450f, 1f))
        page.endTracking()
        assertFalse(page.tracking)
        page.restoreFrame()
        assertEquals(1f, page.progress, 0f)
        assertFalse(page.horizontal || page.tracking || page.reversible)
        assertEquals(0f, page.releaseSpeed, 0f)
        assertEquals(Depth(1f, 0f, 0f, -0f), pageDepth(0f, 390f, true))
        assertEquals(Depth(.959f, 14f, .3f, -54f), pageDepth(1f, 390f, true))
        assertEquals(28f, pageDepth(.5f, 390f, true, nested = true).radius, 0f)
    }

    @Test
    fun verticalResistanceIsSymmetricAndBounded() {
        val offsets = (0..100).map { rubberBand(it * 10f, 600f) }
        assertEquals(0f, offsets.first(), 0f)
        assertTrue(offsets.last() < 600f)
        assertEquals(-offsets.last(), rubberBand(-1000f, 600f), 0f)
        val steps = offsets.zipWithNext { a, b -> b - a }
        assertTrue(steps.zipWithNext().all { (a, b) -> a > b && b > 0f })
    }

    @Test
    fun cancellationInTheMiddleOfTakeoverAlwaysReleasesOwnership() {
        val route = Route("entry").apply {
            horizontal = true
            progress = .73f
            closing = true
            releaseSpeed = 1.4f
        }
        try {
            route.duringTakeover {
                assertTrue(route.tracking)
                assertEquals(1.4f, route.releaseSpeed, 0f)
                throw kotlinx.coroutines.CancellationException("pointer detached")
            }
            fail("Cancellation must propagate")
        } catch (_: kotlinx.coroutines.CancellationException) {
            assertFalse(route.tracking)
            assertFalse(route.closing)
        }
    }
    @Test
    fun calibratedSpringKeepsVelocityAndRespectsMotionPreference() {
        assertEquals(.91f, Motion.damping, 0f)
        val initial = AnimationVector1D(.4f)
        val speed = AnimationVector1D(.8f)
        val target = AnimationVector1D(1f)
        for (level in Movement.entries) {
            val spec = level.spec<Float>(Motion.focus).vectorize(Float.VectorConverter)
            assertEquals(level.ms(Motion.focus) * 1_000_000L, spec.getDurationNanos(initial, target, speed))
            if (level.full) {
                assertEquals(initial.value, spec.getValueFromNanos(0L, initial, target, speed).value, .0001f)
                assertEquals(speed.value, spec.getVelocityFromNanos(0L, initial, target, speed).value, .0001f)
            }
        }
    }

    @Test
    fun overscrollLeavesHorizontalTravelToTheChildAndUnwindsBeforeScrolling() {
        val effect = ElasticOverscroll(Movement.Standard).createOverscrollEffect()
        val source = NestedScrollSource.UserInput
        val drag = Offset(80f, 30f)
        assertEquals(Offset(0f, 30f), effect.applyToScroll(drag, source) { Offset.Zero })
        assertTrue(effect.isInProgress)
        val reverse = Offset(-65f, -45f)
        assertEquals(reverse, effect.applyToScroll(reverse, source) {
            assertEquals(Offset(-65f, -15f), it)
            it
        })
        assertFalse(effect.isInProgress)
    }
}
