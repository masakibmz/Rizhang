package app.shizhang.pocketledger

import org.junit.Assert.*
import org.junit.Test

class EntryDigitsTest {
    @Test fun onlyNewDigitsAppearIncludingRepeatedKeysAndDoubleZero() {
        assertEquals(7..7, changedAmountDigits("¥1217.3", "¥1217.33"))
        assertEquals(6..7, changedAmountDigits("USD 12.00", "USD 1200.00"))
        assertEquals(1..1, changedAmountDigits("¥0.00", "¥1.00"))
        assertEquals(2..2, changedAmountDigits("¥1.00", "¥12.00"))
        assertNull(changedAmountDigits("¥1217.33", "¥1217.3"))
        assertNull(changedAmountDigits("¥1217.33", "¥1217.33"))
        assertNull(changedAmountDigits("¥0.00", "USD 0.00"))
        assertNull(changedAmountDigits("¥••••", "¥1217.33"))
        assertNull(changedAmountDigits("¥1217.33", "¥••••"))
        assertNull(changedAmountDigits("", "¥1217.33"))
    }
}
