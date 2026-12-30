package app.shizhang.pocketledger

import java.time.YearMonth
import kotlin.math.*

// ScrollLayout.h: the fixed header and the scrollable card share the same inset.
internal class ReportLayout(width: Double) {
    val card = width - 32
    val segment = min(108.0, floor((card - 80) * .5)).coerceAtLeast(1.0)
    val plotWidth = card - 16
    val plotHeight = min(300.0, width * .71)
    val nav = card - 3 * 44 - 4
    val cardHeight = 44 + plotHeight + 8
}

internal class RankColumns(width: Float) {
    val right = width - 18
    val price = min(128f, (right - 52) * .55f).coerceAtLeast(0f)
    val percent = right - 51
    val track = (percent - 52 - 8).coerceAtLeast(0f)
}

internal fun detailTitleWidth(card: Float, title: Float, amount: Float): Float {
    val space = card - 2 * 16 - 44 - 10
    return min(title, max(space * .39f, space - 10 - amount)).coerceAtLeast(0f)
}

internal fun reportEnd(month: YearMonth, end: YearMonth, annual: Boolean, reset: Boolean = false) = when {
    annual -> month.withMonth(12)
    reset || month > end || month < end.minusMonths(5) -> month
    else -> end
}
