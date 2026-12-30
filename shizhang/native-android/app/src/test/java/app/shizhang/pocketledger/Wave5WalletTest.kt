package app.shizhang.pocketledger

import androidx.compose.ui.geometry.Offset
import kotlin.math.*
import org.junit.Assert.*
import org.junit.Test

class Wave5WalletTest {
    @Test fun overviewAndFourPassStack() {
        assertEquals(128, walletSummary(420f))
        assertEquals(137, walletSummary(650f))
        assertEquals(142, walletSummary(800f))
        assertEquals(36, WalletHeading)
        val stack = WalletLayout(390f, 530f, 12)
        assertEquals(358f, stack.span, .001f)
        assertEquals(74f, stack.band, .001f)
        assertEquals(3, stack.peers)
        assertEquals(26f, stack.heading, .001f)
        assertEquals(32f, stack.logo, .001f)
        assertEquals(4, (0 until stack.count).count { stack.pose(it, 0f).alpha > 0 })
        val tight = WalletLayout(390f, 290f, 3)
        assertEquals(2, tight.peers)
        assertTrue(tight.tilt in 0f..1f && tight.tilt < 1)
        assertTrue(tight.heading in 11.5f..26f)
        assertTrue(tight.logo in 18f..32f)
    }

    @Test fun staggerReversesAndCaps() {
        for (i in 0..16) {
            assertEquals(9 * min(i, 8), walletDelay(i, 16, true))
            assertEquals(72, walletDelay(i, 16, true) + walletDelay(i, 16, false))
        }
        assertEquals(27, walletDelay(0, 3, false))
        assertEquals(0, walletDelay(3, 3, false))
        assertEquals(.5f, walletPeek(.24f, 0f), .0001f)
        assertEquals(0f, walletPeek(0f, 1f), 0f)
        assertEquals(0f, walletFull(.45f), 0f)
        assertEquals(1f, walletFull(.96f), 0f)
    }

    @Test fun gripAndVelocityDriveDampedAxes() {
        val p = StackPose(scale = .84f, roll = .045f, dx = 10f, y = 140f)
        val anchor = Offset(78f, -39f)
        val v = CardProjection(p, 220f).project(anchor.x, anchor.y)
        assertTrue((p.grab(v.x + p.dx, v.y + p.y) - anchor).getDistance() < .001f)
        val tilt = WalletTilt(p)
        val first = tilt.step(p, Offset(2300f, 1500f), anchor, 390f, 220f, .016f)
        assertTrue(first.pitch in .001f.. .19f && first.yaw < 0 && first.roll > p.roll)
        val rest = tilt.step(first, Offset.Zero, anchor, 390f, 220f, .7f)
        assertEquals(.12f * 39 / 220, rest.pitch, .0001f)
        assertEquals(.11f * 78 / 390, rest.yaw, .0001f)
        assertEquals(0f, rest.roll, .0001f)
        val slow = DampAxis()
        val fast = DampAxis()
        repeat(30) { slow.step(.15f, 1f / 60) }
        repeat(60) { fast.step(.15f, 1f / 120) }
        assertEquals(slow.angle, fast.angle, .00001f)
        assertEquals(0f, slow.step(0f, 1f), 0f)
    }

    @Test fun foldedFocusCanGoPastLastVisibleRow() {
        val order = WalletOrder(9, 1, false)
        val to = order.target(1, 1, 7 * 64f, 64f, 8)
        assertEquals(7, order.rank(to))
        assertEquals(order.index(4), order.focus(to, 3))
        val names = List(9) { it.toString() }
        val next = order.reordered(names, 1, to)
        assertEquals("1", next[to])
        assertEquals(next[order.focus(to, 3)], names[order.slot(order.focus(to, 3), to, 1)])
        assertEquals(1, foldEdge(170f, 21f, 390f, 9f, 390f))
        assertEquals(-1, foldEdge(170f, 370f, 390f, 9f, 390f))
        assertEquals(-1, foldEdge(35f, 150f, 390f, 9f, 390f))
        assertEquals(1, foldEdge(360f, 150f, 390f, 9f, 390f))
        assertEquals(0, foldEdge(180f, 150f, 390f, 9f, 390f))
    }

    @Test fun liftedCardStartsAtItsActualSlantedEdge() {
        val stack = WalletLayout(390f, 480f, 8)
        for (depth in 1..3) {
            val left = stack.foldBoundary(depth, -stack.full / 2)
            val right = stack.foldBoundary(depth, stack.full / 2)
            assertTrue(left in 1f..stack.h && right in 1f..stack.h)
            assertNotEquals(left, right, .1f)
        }
        assertEquals(.935f, walletRetreat(1f), .0001f)
        assertEquals(1f, walletRetreat(0f), 0f)
    }

    @Test fun projectionAndTrayStayStable() {
        for (n in listOf(-3, -1, 1, 3)) {
            val yaw = (n * PI / 2).toFloat()
            assertTrue(abs(cos(safeYaw(yaw))) > .003f)
            val point = CardProjection(StackPose(yaw = yaw), 200f).project(130f, 30f)
            assertTrue(point.x.isFinite() && point.y.isFinite() && abs(point.x) > .1f)
        }
        assertEquals(.7f, safeYaw(.7f), 0f)
        assertEquals(0x3a1820 to 0xff9aa8, dropColors(true, false))
        assertEquals(0xffdfe3 to 0x902138, dropColors(false, false))
        assertEquals(0x94223b to 0xffffff, dropColors(true, true))
        assertEquals(dropColors(true, true), dropColors(false, true))
    }
}
