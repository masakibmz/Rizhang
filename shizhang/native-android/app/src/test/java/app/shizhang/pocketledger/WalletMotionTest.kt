package app.shizhang.pocketledger

import kotlin.math.*
import org.junit.Assert.*
import org.junit.Test

class WalletMotionTest {
    @Test
    fun expandingKeepsTheSelectedRowInsideTheGrid() {
        for (width in listOf(320f, 375f, 390f, 430f, 440f)) {
            for (room in listOf(200f, 320f, 398f, 460f)) for (count in 2..31) {
                val layout = WalletLayout(width, room, count)
                val half = layout.mini / PassRatio / 2
                for (i in 0 until count) for (start in listOf(0f, layout.maxGridScroll, 5000f)) {
                    val scroll = layout.revealRow(i, start)
                    val y = layout.grid(i, scroll).y
                    assertTrue(y - half >= -.001f && y + half <= room + .001f)
                    assertEquals(scroll, layout.revealRow(i, scroll), .001f)
                }
            }
        }
    }

    @Test
    fun wholeCardClearsEveryNearerCardBeforeChangingLayers() {
        for (w in listOf(320f, 375f, 430f)) for (n in listOf(2, 3, 7, 32)) {
            val s = WalletLayout(w, 380f, n)
            val lifted = s.pose(0, 0f).copy(y = s.base - 51, lift = 1f, pitch = .12f)
            for (depth in 1..s.peers) {
                val target = s.pose(s.wrap(-depth), 0f)
                val edge = s.placeBehind(lifted, target, SeatCrossing)
                val bottom = edge.y + s.full * edge.scale / PassRatio / 2
                for (d in 0 until depth) {
                    val q = s.pose(s.wrap(-d), 0f)
                    val top = q.y - s.full * q.scale * (cos(q.roll) / PassRatio + abs(sin(q.roll))) / 2
                    assertTrue(bottom < top)
                }
                for (i in 0..60) {
                    val pose = s.placeBehind(lifted, target, i / 60f)
                    assertEquals(1f, pose.alpha, 0f)
                }
                assertEquals(target.y, s.placeBehind(lifted, target, 1f).y, .0001f)
            }
        }
    }

    @Test
    fun poses() {
        for (w in 320..440) for (n in 0..35) {
            val stack = WalletLayout(w.toFloat(), 388f, n)
            val a = stack.pose(0, 0f)
            assertEquals(0f, a.roll, 0f)
            assertEquals(1f, a.face, 0f)
            if (n >= 4) {
                assertEquals(3, stack.peers)
                assertTrue(stack.pose(n - 1, 0f).dx > 0)
                assertTrue(stack.pose(n - 2, 0f).dx < 0)
                assertTrue(stack.pose(n - 3, 0f).dx > 0)
                assertEquals(a, stack.insert(0, 0, 1f))
            }
        }
    }

    @Test
    fun gesture() {
        for (n in 2..12) for (hz in listOf(60, 90, 120)) for (v in -8000..8000 step 500) {
            val s = WalletLayout(390f, 380f, n)
            val g = CardGlide(.12f, 1, v.toFloat(), s.stride)
            var last = 0f
            var hit = false
            for (k in 0..hz) {
                val t = k.toFloat() / hz
                val x = g.at(t)
                assertTrue(x >= last - .0001f && x <= 1f)
                if (abs(x - s.anchor(x)) > .001f) assertEquals(1, s.landing(x, x, 0f, 1))
                if (g.landed(t) && !hit) {
                    assertTrue(x >= .99f)
                    hit = true
                }
                last = x
            }
            assertTrue(hit)
            if (n == 2) assertTrue(abs(s.drag(0f, 900f) * s.stride) < 14f)
            else assertEquals(1f, s.drag(0f, -900f), 0f)
        }
    }

    @Test
    fun turnAndSort() {
        val a = StackPose(-9f, 512f, .82f, -.045f)
        assertEquals(a.y, turnPose(a, 140f, 0f).y, 0f)
        assertTrue(cos(turnPose(a, 140f, .5f).yaw) < 0)
        assertEquals(140f, turnPose(a, 140f, 1f).y, .001f)
        assertEquals(
            listOf("C", "H", "A", "B"),
            deckOrder(listOf("A", "H", "B", "C"), listOf("A", "B", "C"), 2, 0),
        )
    }

    @Test
    fun shardsCoverWholeSurface() {
        var area = 0f
        for (i in 0..44) {
            val q = shardPolygon(i)
            for (j in q.indices) {
                val a = q[j]
                val b = q[(j + 1) % q.size]
                area += .5f * (a.x * b.y - a.y * b.x)
            }
        }
        assertEquals(PassRatio, area, .0001f)
    }
}
