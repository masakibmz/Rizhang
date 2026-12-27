package app.shizhang.pocketledger

import org.junit.Assert.*
import org.junit.Test

class WalletReorderTest {
    @Test
    fun wrappedStackMovesTheVisibleSlotAndKeepsHiddenAccountsFixed() {
        val names = listOf("A", "B", "C", "D", "E")
        val all = listOf("A", "hidden1", "B", "C", "hidden2", "D", "E")
        val order = WalletOrder(names.size, 0, false)
        val to = order.target(0, 0, 90f, 45f, 3)
        assertEquals(3, to)
        val next = deckOrder(all, names, 0, to, order)
        assertEquals(listOf("E", "hidden1", "B", "C", "hidden2", "A", "D"), next)
        assertEquals("E", names[order.slot(order.front, to, 0)])
    }

    @Test
    fun previewAndPersistenceAgreeForEveryFrontAndDepth() {
        for (n in 2..15) for (front in 0 until n) {
            val names = List(n) { "card" + it }
            val order = WalletOrder(n, front, false)
            val depths = 0..minOf(n - 1, 3)
            for (start in depths) for (end in depths) {
                val from = order.index(start)
                val to = order.index(end)
                val visible = depths.map { names[order.index(it)] }.toMutableList()
                visible.add(end, visible.removeAt(start))
                val next = order.reordered(names, from, to)
                assertEquals(visible, depths.map { next[order.index(it)] })
                assertEquals(visible.first(), names[order.slot(front, to, from)])
                for (i in names.indices) assertEquals(names[i], next[order.slot(i, from, to)])
                assertEquals(names, order.reordered(next, to, from))
            }
        }
    }

    @Test
    fun reverseAndCancelReturnToTheOriginalSeatWithoutChattering() {
        val deck = WalletOrder(6, 1, false)
        val card = deck.index(2)
        val near = deck.index(1)
        assertEquals(card, deck.target(card, card, -25f, 50f, 3))
        assertEquals(near, deck.target(card, card, -32f, 50f, 3))
        assertEquals(near, deck.target(card, near, -23f, 50f, 3))
        assertEquals(card, deck.target(card, near, 0f, 50f, 3))
        assertEquals(deck.front, deck.target(card, card, -999f, 50f, 3))
        assertEquals(deck.index(3), deck.target(card, card, 999f, 50f, 3))
        assertEquals(0, WalletOrder(1, 0, false).target(0, 0, 100f, 0f, 0))
    }

    @Test
    fun gridStillUsesRowMajorOrder() {
        val names = listOf("A", "B", "C", "D")
        val grid = WalletOrder(4, 2, true)
        assertEquals(listOf("B", "C", "D", "A"), grid.reordered(names, 0, 3))
        assertEquals(names, grid.reordered(names, 2, 2))
    }
}
