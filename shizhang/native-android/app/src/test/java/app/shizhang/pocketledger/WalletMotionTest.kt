package app.shizhang.pocketledger

import kotlin.math.*
import androidx.compose.ui.geometry.Rect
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
                assertEquals(a, stack.arrivalSeat(0, false, CardArrivalEnd))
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
    fun previewLandsInBothLayoutsAfterOneTurn() {
        val from = Rect(22f,138f,152f,219f)
        for (w in listOf(320f,390f,440f)) for (grid in listOf(false,true)) {
            val deck = WalletLayout(w,390f,7)
            val dest = if(grid) Rect(19f,310f,180f,410f) else Rect(28f,440f,w-28,660f)
            val start = arrivalPose(from,dest,w,844f,grid,0f)
            assertEquals(from.center.x,w/2+start.dx,.001f)
            assertEquals(from.center.y,start.y,.001f)
            assertTrue(cos(arrivalPose(from,dest,w,844f,grid,CardFlight*.5f).yaw)<-.99f)
            for (hz in listOf(60,90,120)) {
                var prior=0f
                for(frame in 0..2*hz){
                    val time=frame.toFloat()/hz
                    val pose=arrivalPose(from,dest,w,844f,grid,time)
                    assertTrue(pose.yaw>=prior&&pose.scale>0&&pose.y.isFinite())
                    prior=pose.yaw
                    if(time>=CardFlight){
                        assertEquals(dest.center.y,pose.y,.001f)
                        assertEquals(dest.width,pose.scale*(w-18),.001f)
                        assertEquals(2*PI.toFloat(),pose.yaw,.001f)
                    }
                }
            }
            for(index in 1..6){
                val rest=deck.arrivalSeat(index,grid,CardArrivalEnd)
                val first=deck.arrivalSeat(index,grid,CardContact+.02f)
                if(grid&&index<=2)assertTrue(abs(first.dx-rest.dx)+abs(first.y-rest.y)>1f)
                for(i in 0..50){
                    val pose=deck.arrivalSeat(index,grid,CardContact+i*.01f)
                    if(!grid)assertTrue(pose.y>=rest.y&&pose.y-rest.y<=2.7f)
                    assertTrue(pose.scale.isFinite()&&abs(pose.pitch)<=.24f)
                }
            }
        }
    }

    @Test
    fun removeAndUndoRestoreDefaultAndPlansWithoutChangingHistory() {
        val id = "日用卡"
        val rows = listOf(Bill(from=id, amount=200).toJson()).array()
        val plans = listOf(json("account" to id,"enabled" to true)).array()
        val prior=Book(newBook().put("rows",rows).put("savingPlans",plans).put("account",id))
        val published=Book(prior.setRemoved(id,true).put("revision",1))
        assertTrue(id in published.removed)
        assertTrue(published.defaultAccount.isBlank())
        assertFalse(published.plans.single().flag("enabled"))
        val restored=Book(published.restoreWalletRemoval(prior,published))
        assertFalse(id in restored.removed)
        assertEquals(id,restored.defaultAccount)
        assertTrue(restored.plans.single().flag("enabled"))
        assertEquals(rows.toString(),restored.raw.getJSONArray("rows").toString())
        assertThrows(IllegalArgumentException::class.java) {
            restored.restoreWalletRemoval(prior,published)
        }
    }

    @Test
    fun trayUsesTheCardEdgeAndDustStartsAtTheBottom() {
        for (mini in listOf(false,true)) {
            val zoom=if(mini).47f else 1f
            val card=StackPose(scale=zoom,y=414-100*zoom)
            assertTrue(card.touchesTray(321f,400f,mini))
            assertFalse(card.copy(y=card.y-2).touchesTray(321f,400f,mini))
            assertFalse(card.copy(dx=400f).touchesTray(321f,400f,mini))
        }
        val grains=List(108*67){WalletGrain(it,350f)}
        assertTrue(grains.all {it.start>=0 && it.life>0 && it.start+it.life<=1.001f && it.dy>0})
        assertTrue(grains.take(108).map{it.start}.average()-grains.takeLast(108).map{it.start}.average()>.4)
    }
}
