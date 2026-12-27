package app.shizhang.pocketledger

import kotlin.math.*
import org.junit.Assert.*
import org.junit.Test

class WalletTurnTest {
    @Test
    fun everyRearCardChangesDepthOnlyAtTheFirstEdge() {
        for (depth in 1..3) for (side in listOf(-1f, 1f)) {
            val src = StackPose(dx = side * 8, y = 320f, depth = depth.toFloat(), face = 0f)
            var raised = false
            var switches = 0
            for (step in 0..2000) {
                val p = step / 2000f
                val pose = turnPose(src, 120f, p)
                val next = turnAboveDeck(src, p)
                if (raised != next) {
                    assertTrue(abs(cos(pose.yaw)) < .01f)
                    assertTrue(abs(pose.yaw) < PI)
                    switches++
                }
                if (!next) {
                    assertTrue(cos(pose.yaw) >= 0f)
                    assertEquals(0f, deckRetreat(src, p), 0f)
                } else if (!raised) assertTrue(deckRetreat(src, p) < .001f)
                raised = next
            }
            assertEquals(1, switches)
            assertTrue(raised)
        }
    }

    @Test
    fun draggingBackAndForthKeepsTheOriginalStackSlot() {
        val layout = WalletLayout(360f, 334f, 6)
        for (rank in 1..layout.peers) {
            val source = layout.pose(layout.wrap(-rank), 0f)
            val flight = WalletFlight(source, layout.full, 340f, layout.room, false)
            val page = Route("accountInfo", "card", flight)
            page.topY = 160f
            for (p in listOf(0f, .27f, .41f, .32f, .98f, 1f, .7f, .37f, .13f, 0f)) {
                page.progress = p
                val inside = flight.inDeck(page, 2f)
                if (p <= .32f) {
                    val moving = flight.pose(page, 2f)
                    assertEquals(1f, inside.alpha, 0f)
                    assertEquals(source.depth, inside.depth, 0f)
                    assertEquals(moving.y, inside.y + flight.deckTop, .001f)
                    assertEquals(
                        moving.scale * flight.detailWidth,
                        inside.scale * layout.full,
                        .001f,
                    )
                } else assertEquals(0f, inside.alpha, 0f)
                if (p == 0f) assertEquals(source, inside)
            }
        }
    }

    @Test
    fun foregroundAndClippedGridTilesKeepTheirBounds() {
        for (w in listOf(320f, 360f, 411f, 440f)) {
            val layout = WalletLayout(w, 300f, 9)
            for (p in listOf(layout.pose(0, 0f), layout.grid(2, layout.rowHeight + 14f))) {
                val flight = WalletFlight(p, layout.full, 310f, layout.room, p.dx != 0f)
                assertEquals(310f + p.y, flight.initial.y, .001f)
                assertEquals(
                    p.scale * layout.full,
                    flight.initial.scale * flight.detailWidth,
                    .001f,
                )
                for (step in 0..60) assertTrue(turnAboveDeck(p, step / 60f))
            }
        }
    }
}
