package app.shizhang.pocketledger

import androidx.compose.ui.graphics.Color
import java.time.YearMonth
import java.util.Locale
import kotlin.math.*
import org.json.JSONObject

fun Bill.categoryKey() = category.ifBlank { type }
fun Bill.reportValue(income: Boolean) = if (income) income() else expense()

internal class GroupSum(
    val name: String, val cents: Long, val bills: List<Bill>, val color: Color, val order: Int,
)
private val dialKeys = compareBy<GroupSum> { it.order }.thenBy { it.name }

internal class ReportData(val rows: List<Bill>, val income: Boolean, library: JSONObject) {
    val totals = rows.sumBills()
    val net = if (income) totals.income else totals.expense
    val included = rows.filter { it.reportValue(income) != 0L }
    val groups: Map<String, GroupSum>
    val ranking: List<GroupSum>
    val ring: List<GroupSum>
    val total: Double
    init {
        val palette = library.optJSONArray("dialPalette")
        val order = library.dict("dialOrder")
        groups = included.groupBy { it.categoryKey() }.mapValues { (name, items) ->
            val index = order.optInt(standard(name), 1000 + (name.firstOrNull()?.code ?: 0))
            val ink = if (palette == null || palette.length() == 0) 0x4269f5
                else palette.getInt(index % palette.length())
            GroupSum(name, items.sumOf { it.reportValue(income) }, items, rgb(ink), index)
        }
        ranking = groups.values.sortedWith(compareByDescending<GroupSum> { it.cents }.thenBy { it.name })
        ring = ranking.filter { it.cents > 0 }.sortedWith(dialKeys)
        total = ring.sumOf { it.cents.toDouble() }.coerceAtLeast(1.0)
    }
}

internal class ReportBar(data: ReportData, focus: String) {
    val amount = if (focus.isEmpty()) data.net else data.groups[focus]?.cents ?: 0L
    val keys = data.groups.values.filter {
        amount != 0L && it.cents != 0L && (it.cents < 0) == (amount < 0) &&
            (focus.isEmpty() || focus == it.name)
    }.sortedWith(dialKeys)
    private val magnitude = keys.sumOf { abs(it.cents.toDouble()) }
    val shares = DoubleArray(keys.size) { abs(keys[it].cents.toDouble()) / magnitude }
    fun share(key: String): Double {
        for (i in keys.indices) if (keys[i].name == key) return shares[i]
        return 0.0
    }
}

// Keep the last six or twelve buckets. A new ledger snapshot gets a new cache.
internal class ReportCache(private val book: Book, private val library: JSONObject, private val income: Boolean) {
    private var buckets = emptyMap<YearMonth, ReportData>()
    fun window(end: YearMonth, annual: Boolean): ReportWindow {
        val dates = if (annual) (1..12).map { YearMonth.of(end.year, it) }
            else (5 downTo 0).map { end.minusMonths(it.toLong()) }
        buckets = dates.associateWith { buckets[it] ?: ReportData(book.period(it.toString()), income, library) }
        return ReportWindow(dates, buckets.values.toList(),
            if (annual) ReportData(book.period(end.toString().take(4)), income, library) else null)
    }
}

internal class ReportWindow(
    val dates: List<YearMonth>, val months: List<ReportData>, val year: ReportData?,
) {
    private val all = months.map { ReportBar(it, "") }
    fun bars(key: String) = if (key.isEmpty()) all else months.map { ReportBar(it, key) }
}

internal fun shortBar(value: Long, compact: Boolean, hidden: Boolean): String {
    val magnitude = abs(value.toDouble())
    return when {
        hidden -> "•••"
        value == 0L -> "—"
        magnitude >= 1e10 -> "%.1f亿".format(Locale.ROOT, value / 1e10)
        magnitude >= 1e6 -> "%.1f万".format(Locale.ROOT, value / 1e6)
        compact && magnitude >= 1e4 -> "%.0f".format(Locale.ROOT, value / 100.0)
        compact && magnitude >= 1e3 && value % 100 != 0L -> "%.1f".format(Locale.ROOT, value / 100.0)
        value % 100 != 0L -> decimal(value)
        else -> (value / 100).toString()
    }
}

internal data class ReportSelection(val month: YearMonth, val focus: String = "") {
    fun column(target: YearMonth, annual: Boolean, key: String?): ReportSelection {
        if (target != month) return ReportSelection(target,
            if (!annual && focus.isEmpty()) key.orEmpty() else focus)
        return if (key == null) this else copy(focus = if (focus == key) "" else key)
    }
}

internal class ReportPan(val original: ReportSelection) {
    var current = original
    fun finish(cancelled: Boolean) = if (cancelled) original else current
}
