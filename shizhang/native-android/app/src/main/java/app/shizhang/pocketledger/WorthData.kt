package app.shizhang.pocketledger

import java.time.LocalDate
import java.util.Locale
import kotlin.math.*

internal data class WorthPrivacy(val hidden: Boolean, val cardHidden: Boolean, val holding: Boolean = false) {
    val masked get() = cardHidden || hidden && !holding
    fun press(active: Boolean) = copy(holding = active && hidden && !cardHidden)
    fun release() = copy(holding = false)
}

internal data class WorthPoint(val day: Int, val value: Long, val coverage: Int)

internal class WorthSeries(val points: List<WorthPoint>, val missing: Int, val excluded: Int, val adjusted: Boolean) {
    fun index(day: Int): Int {
        val found = points.binarySearchBy(day) { it.day }
        return if (found < 0) -found - 2 else found
    }
}

internal fun Book.worthHistory(account: String, today: LocalDate): WorthSeries {
    val last = today.toEpochDay().toInt()
    val opening = mutableMapOf<String, Long>()
    val bounds = mutableMapOf<String, Int>()
    val changes = sortedMapOf(last to 0L)
    val starts = mutableMapOf<Int, Int>()
    var missing = 0
    var excludedCount = 0
    var adjusted = false
    fun stamp(date: String): Int {
        val day = runCatching { LocalDate.parse(date.take(10)).toEpochDay().toInt() }.getOrNull()
        if (day == null || day > last) { adjusted = true; return last }
        return day
    }
    for (key in accounts) {
        if (account.isNotEmpty() && key != account) continue
        if (account.isEmpty() && key in excluded) { excludedCount++; continue }
        val funds = balance(key)
        if (funds == null) { missing++; continue }
        opening[key] = funds
        val since = wallet.dict(key).str("worthSince")
        if (since.length >= 10) bounds[key] = stamp(since)
    }
    val events = raw.objects("adjustments").filter {
        val key = it.str("account")
        key in opening && it.flag("credit") == isCredit(key)
    }
    for (event in events) if (!event.flag("known")) {
        val key = event.str("account")
        bounds[key] = max(bounds[key] ?: Int.MIN_VALUE, stamp(event.str("date")))
    }
    fun delta(key: String, day: Int, amount: Long) {
        if (day < (bounds[key] ?: Int.MIN_VALUE)) return
        changes[day] = (changes[day] ?: 0L) + amount
        opening[key] = opening.getValue(key) - amount
    }
    for (event in events) if (event.flag("known"))
        delta(event.str("account"), stamp(event.str("date")), event.long("delta"))
    for (r in rows) {
        val from = r.from in opening
        val to = r.move && r.from != r.to && r.to in opening
        if (!from && !to) continue
        val day = stamp(r.date)
        if (from) delta(r.from, day, r.physicalFlow(r.from))
        if (to) delta(r.to, day, r.physicalFlow(r.to))
    }
    val first = min(changes.firstKey(), bounds.values.minOrNull() ?: last)
    for ((key, value) in opening) {
        val day = bounds[key] ?: first
        changes[day] = (changes[day] ?: 0L) + value
        starts[day] = (starts[day] ?: 0) + 1
    }
    var total = 0L
    var known = 0
    val points = changes.mapNotNull { (day, amount) ->
        total += amount
        known += starts[day] ?: 0
        if (known > 0) WorthPoint(day, total, known) else null
    }
    return WorthSeries(points, missing, excludedCount, adjusted)
}

internal class WorthRange(val series: WorthSeries, days: Int) {
    val last = series.points.last().day
    val first = max(series.points.first().day, if (days == 0) Int.MIN_VALUE else last - days + 1)
    val start = series.index(first)
    val origin = series.points[start].value
    val indices = mutableListOf(start)
    var low = origin
    var high = origin
    init {
        val points = series.points
        fun bucket(i: Int) = (points[i].day - first) * 260 / max(1, last - first)
        var i = start + 1
        while (i < points.size) {
            val column = bucket(i)
            var lo = i
            var hi = i
            do {
                val v = points[i].value
                low = min(low, v)
                high = max(high, v)
                if (v < points[lo].value) lo = i
                if (v > points[hi].value) hi = i
                i++
            } while (i < points.size && bucket(i) == column)
            indices += min(lo, hi)
            if (lo != hi) indices += max(lo, hi)
            if (i - 1 != hi && i - 1 != lo) indices += i - 1
        }
    }
    fun x(day: Int) = if (last == first) .5f else (day - first).coerceAtLeast(0).toFloat() / (last - first)
    fun y(value: Long) = if (low == high) .5f else
        (high - value).toULong().toFloat() / (high - low).toULong().toFloat()
    val ticks = worthAxis(low, high)
}

internal fun worthAxis(minimum: Long, maximum: Long): List<Pair<Long, String>> {
    if (minimum >= maximum) return listOf(minimum to tickLabel(minimum, 0))
    val span = (maximum - minimum).toULong()
    val target = (span / 5u).toLong() + if (span % 5u != 0uL) 1 else 0
    var step = 1L
    while (step <= target / 10) step *= 10
    if (step < target) step *= when { target <= 2 * step -> 2; target <= 5 * step -> 5; else -> 10 }
    val rem = minimum % step
    var tick = minimum + if (rem > 0) step - rem else -rem
    return buildList {
        while (size < 6) {
            add(tick to tickLabel(tick, step))
            if ((maximum - tick).toULong() < step.toULong()) break
            tick += step
        }
    }
}

private fun tickLabel(value: Long, step: Long): String {
    val sign = if (value < 0) "−¥" else "¥"
    val mag = abs(value).toULong()
    val unit = when {
        mag >= 10000000000uL && (step == 0L || step >= 100000000L) -> 10000000000uL
        mag >= 1000000uL && (step == 0L || step >= 10000L) -> 1000000uL
        else -> return sign + java.math.BigDecimal.valueOf(value, 2).abs().stripTrailingZeros().toPlainString()
    }
    val format = when {
        mag % unit == 0uL -> "%.0f"
        mag % (unit / 10u) == 0uL -> "%.1f"
        else -> "%.2f"
    }
    return sign + format.format(Locale.ROOT, mag.toDouble() / unit.toDouble()) + if (unit == 1000000uL) "万" else "亿"
}
