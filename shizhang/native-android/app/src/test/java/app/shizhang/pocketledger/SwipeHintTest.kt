package app.shizhang.pocketledger

import org.junit.Assert.*
import org.junit.Test

class SwipeHintTest {
    @Test
    fun dismissalIsImmediateAndIsolatedByGesture() {
        assertNotEquals(SwipeHint.Receipt.key, SwipeHint.Card.key)
        val receipt = SwipeHintState(SwipeHint.Receipt, false)
        val card = SwipeHintState(SwipeHint.Card, false)
        receipt.enter(.5f, Movement.Standard)
        assertTrue(receipt.showing)
        assertEquals(1f, receipt.nudge, 0f)
        receipt.dismiss()
        receipt.enter(.7f, Movement.Standard)
        assertFalse(receipt.showing)
        assertEquals(0f, receipt.alpha, 0f)
        assertEquals(0f, receipt.nudge, 0f)
        assertFalse(card.finished)
        card.enter(1f, Movement.Standard)
        assertTrue(card.showing)
        assertEquals(0f, card.nudge, 0f)
        val reopened = SwipeHintState(SwipeHint.Receipt, true)
        reopened.enter(.5f, Movement.Standard)
        assertFalse(reopened.showing)
    }

    @Test
    fun motionPreferencesPreserveTextWithoutMovingCardsOrReceipts() {
        for (mode in listOf(Movement.Reduced, Movement.Off)) for (kind in SwipeHint.entries) {
            val hint = SwipeHintState(kind, false)
            for (frame in 0..100) {
                hint.enter(frame / 100f, mode)
                assertEquals(0f, hint.nudge, 0f)
            }
            assertEquals(1f, hint.alpha, 0f)
            hint.exit(1f)
            assertEquals(0f, hint.alpha, 0f)
        }
    }
}
