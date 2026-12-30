package app.shizhang.pocketledger

import androidx.compose.animation.*
import androidx.compose.animation.core.*
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.input.pointer.*
import androidx.compose.ui.platform.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.*
import java.time.*
import java.util.Locale
import kotlin.math.*
import kotlinx.coroutines.*

internal class TrendPart(val rows: List<Bill>, income: Boolean) {
    val amount = rows.sumOf { it.reportValue(income) }
}

internal class TrendSeries(rows: List<Bill>, income: Boolean) {
    val total = TrendPart(rows, income)
    val periods = (rows.groupBy { it.date.take(4) } + rows.groupBy { it.date.take(7) })
        .mapValues { TrendPart(it.value, income) }
}

internal class TrendIndex(rows: List<Bill>, income: Boolean) {
    private val included = rows.filter { it.reportValue(income) != 0L &&
        runCatching { LocalDate.parse(it.day).year in 1..9999 }.getOrDefault(false) }
    val years = included.map { it.date.take(4) }.distinct().sortedDescending()
    private val groups = included.groupBy { it.categoryKey() }
    val names = keys(groups)
    private val root = groups.mapValues { TrendSeries(it.value, income) }
    private val childRows = groups.mapValues { entry -> entry.value.groupBy { it.sub } }
    private val children = childRows.mapValues { entry -> entry.value.mapValues { TrendSeries(it.value, income) } }
    private fun keys(map: Map<String, List<Bill>>) = map.keys.sortedWith(
        compareByDescending<String> { map.getValue(it).size }.thenBy { it })
    fun children(parent: String) = keys(childRows[parent].orEmpty())
    fun series(parent: String, sub: String?) = if (sub == null) root[parent] else children[parent]?.get(sub)
}

@Composable
fun CategoryTrend(filter: ListFilter?) {
    val b = bk
    val s = rz
    val c = pal
    val income = filter?.income == true
    val kind = if (income) "收入" else "支出"
    val page = LocalRoute.current
    var chart by rememberPage("chart") { mutableStateOf(false) }
    var annual by rememberPage("annual") { mutableStateOf(false) }
    var year by rememberPage("year") { mutableStateOf(page.key.take(4)) }
    val index by key(b, income) {
        produceState<TrendIndex?>(null) { value = withContext(Dispatchers.Default) { TrendIndex(b.rows, income) } }
    }
    Column(Modifier.fillMaxSize().background(c.canvas)) {
        Box {
            SheetHeader("收支趋势")
            if (!b.hidden && !annual && index?.names?.isNotEmpty() == true)
                IconTap(if (chart) "List" else "ChartColumn", if (chart) "按月列表" else "月度柱状图",
                    Modifier.align(Alignment.CenterEnd).padding(end = 10.dp, top = 6.dp), c.tint, 17) { chart = !chart }
        }
        val history = index
        if (history == null) {
            Box(Modifier.fillMaxWidth().height(148.dp), contentAlignment = Alignment.Center) { BusyMark(Modifier.size(26.dp)) }
            return@Column
        }
        var parent by rememberPage("parent") { mutableStateOf(
            filter?.parent?.ifEmpty { null } ?: history.names.firstOrNull().orEmpty()) }
        val children = remember(history, parent) { history.children(parent) }
        fun name(key: String) = b.categoryName(kind, "", key)
        fun subName(key: String?) = when (key) {
            null -> "全部细项"
            "" -> "无二级分类"
            else -> b.categoryName(kind, parent, key)
        }
        var child by rememberPage("child") {
            val query = filter?.query.orEmpty().trim()
            mutableStateOf(children.firstOrNull { it.isNotEmpty() && subName(it).equals(query, true) }
                ?: children.firstOrNull { it.isNotEmpty() && it.equals(query, true) })
        }
        val sub = child?.takeIf { it in children }
        val series = history.series(parent, sub)
        if (series == null) {
            CardBox(Modifier.padding(horizontal = Design.inset, vertical = 12.dp)) {
                ReportEmpty("ChartColumn", "暂无可统计的账单", "有${kind}记录后可查看趋势。", "返回") { s.pop() }
            }
            return@Column
        }
        val selectedYear = year.ifEmpty { history.years.first { it in series.periods } }
        LaunchedEffect(selectedYear) { year = selectedYear }
        val periods = remember(history, annual, selectedYear) {
            if (annual) history.years else (1..12).map { "$selectedYear-" + it.toString().padStart(2, '0') }
        }
        val total = if (annual) series.total else series.periods[selectedYear]
        val max = remember(periods, series) { periods.maxOf { abs(series.periods[it]?.amount?.toDouble() ?: 0.0) }.coerceAtLeast(1.0) }
        fun pick(second: Boolean) {
            // A custom category may itself be named “无二级分类”. Keep the picker
            // value for rows without a subcategory distinct from every real key.
            val missing = generateSequence("无二级分类") { "$it " }.first { it !in children }
            val options = if (second) listOf("") + children.map { it.ifEmpty { missing } } else history.names
            val key = parent
            s.choose(Choice(if (second) "${name(parent)} · 二级分类" else "${kind}分类", options,
                if (second) sub?.ifEmpty { missing }.orEmpty() else parent,
                show = { if (!second) name(it) else when (it) {
                    "" -> "全部细项"
                    missing -> "无二级分类"
                    else -> subName(it)
                } },
                tiles = true) {
                if (s.book === b && key == parent) {
                    if (second) child = when (it) { "" -> null; missing -> ""; else -> it }
                    else if (it != parent) { parent = it; child = null }
                }
            })
        }
        fun open(part: TrendPart?, period: String) {
            if (part == null || s.book !== b) return
            val title = name(parent) + if (sub == null) "" else " / ${subName(sub)}"
            s.showList("$period · $title", part.rows, parent, income,
            if (period == "历年") "" else period.removeSuffix("年"), sub)
        }
        BoxWithConstraints(Modifier.weight(1f).padding(horizontal = Design.inset)) {
            val room = maxOf(90.dp, maxHeight - 244.dp)
            val rowH = floor(room.value / 12).coerceIn(44f, 58f).dp
            val width = maxWidth
            val showChart = chart && !annual && !b.hidden
            val scroll = if (room + 244.dp > maxHeight || showChart) Modifier.verticalScroll(rememberScrollState()) else Modifier
            Column(Modifier.fillMaxWidth().then(scroll)) {
                Gap()
                CardBox {
                    Row(Modifier.fillMaxWidth().height(66.dp), verticalAlignment = Alignment.CenterVertically) {
                        for (i in 0..1) {
                            if (i == 1) Box(Modifier.width(.5.dp).height(38.dp).background(c.line))
                            Row(Modifier.weight(1f).fillMaxHeight().hit { pick(i == 1) }.padding(horizontal = 12.dp),
                                verticalAlignment = Alignment.CenterVertically) {
                                if (i == 0) { Tile(parent, 32); Space() }
                                Column(Modifier.weight(1f)) {
                                    FitLabel(if (i == 0) "一级分类" else "二级分类", 12, c.muted)
                                    BoxWithConstraints(Modifier.fillMaxWidth().height(38.dp), contentAlignment = Alignment.CenterStart) {
                                        val title = if (i == 0) name(parent) else subName(sub)
                                        if (title.length * 16 > maxWidth.value) T(title, 14, c.ink, Semi, lines = 2)
                                        else FitLabel(title, 16, c.ink, Semi)
                                    }
                                }
                                Glyph("ChevronRight", 12, c.muted)
                            }
                        }
                    }
                }
                Gap(8)
                Row(Modifier.fillMaxWidth().height(46.dp).padding(start = 4.dp), verticalAlignment = Alignment.CenterVertically) {
                    if (annual) FitLabel("全部年份", 17, c.ink, Semi, Modifier.weight(1f))
                    else Box(Modifier.weight(1f).fillMaxHeight().hit {
                        s.choose(Choice("选择年份", history.years, selectedYear, show = { "${it}年" }) { year = it })
                    }, contentAlignment = Alignment.Center) {
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            FitLabel("${selectedYear}年", 17, c.tint, Semi)
                            Space(5)
                            Glyph("ChevronDown", 14, c.tint)
                        }
                    }
                    Space(6)
                    Segments(listOf("按月", "按年"), if (annual) 1 else 0, Modifier.width(minOf(158.dp, width * .49f))) {
                        annual = it == 1
                    }
                }
                Gap(8)
                Column(Modifier.fillMaxWidth().height(80.dp).clip(round(22)).background(c.soft)
                    .hit(enabled = total != null) { open(total, if (annual) "历年" else "${selectedYear}年") }
                    .padding(horizontal = 16.dp)) {
                    Gap(8)
                    Row(Modifier.height(22.dp), verticalAlignment = Alignment.CenterVertically) {
                        FitLabel((if (annual) "历年" else "全年") + if (income) "收入" else "净支出",
                            14, c.muted, Medium, Modifier.weight(1f))
                        FitLabel("共 ${total?.rows?.size ?: 0} 笔", 13, c.muted, Medium)
                    }
                    Row(Modifier.height(43.dp), verticalAlignment = Alignment.CenterVertically) {
                        Amount(total?.amount ?: 0L, 30, if (b.hidden) c.ink else if (income) c.income else c.expense,
                            Modifier.weight(1f).padding(end = 10.dp))
                        if (total != null) Glyph("ChevronRight", 12, c.muted)
                    }
                }
                Gap()
                key(series, periods) {
                    if (showChart) {
                        TrendPlot(periods, series, income, ::open)
                        Gap()
                    }
                    LazyColumn(Modifier.fillMaxWidth().height(minOf(room, rowH * periods.size))
                        .clip(round(22)).background(c.paper).border(Design.stroke, c.border, round(22))) {
                        itemsIndexed(periods) { i, period ->
                            val part = series.periods[period]
                            val enabled = annual || part != null
                            val amount = part?.amount ?: 0L
                            val color = if (part == null) c.muted else c.ink
                            val stamp = if (annual) 60.dp else 40.dp
                            val split = maxOf(16.dp + stamp + 51.dp, width * .45f)
                            Box(Modifier.fillMaxWidth().height(rowH).background(c.paper).hit(enabled = enabled) {
                                if (annual) { year = period; annual = false } else open(part, period)
                            }) {
                                Row(Modifier.height(rowH - 7.dp).padding(start = 16.dp, end = 13.dp),
                                    verticalAlignment = Alignment.CenterVertically) {
                                    FitLabel(if (annual) "${period}年" else "${i + 1}月", 15, color, Semi, Modifier.width(stamp))
                                    FitLabel("${part?.rows?.size ?: 0} 笔", 13, c.muted,
                                        modifier = Modifier.width(split - 16.dp - stamp))
                                    Amount(amount, 16, color, Modifier.weight(1f), TextAlign.End, weight = Semi)
                                    Space(7)
                                    if (enabled) Glyph("ChevronRight", 12, c.muted, Modifier.width(14.dp)) else Space(14)
                                }
                                if (!b.hidden) Box(Modifier.offset(16.dp, rowH - 10.dp).width(width - 32.dp)
                                    .height(4.dp).background(c.muted.copy(.09f), round(2))) {
                                    if (amount != 0L) Box(Modifier.fillMaxHeight()
                                        .width(maxOf(2.dp, (width - 32.dp) * (abs(amount.toDouble()) / max).toFloat()))
                                        .background(if (amount < 0) c.income else c.tint, round(2)))
                                } else if (i < periods.lastIndex) Box(Modifier.align(Alignment.BottomCenter)) { Line() }
                            }
                        }
                    }
                }
                Gap()
            }
        }
    }
}

// The optional monthly plot shares the signed scale and hit columns with the report.
@Composable
private fun TrendPlot(periods: List<String>, series: TrendSeries, income: Boolean,
    open: (TrendPart?, String) -> Unit) {
    val c = pal
    val values = remember(periods, series) { periods.map { series.periods[it]?.amount ?: 0L } }
    var cursor by rememberSaveable { mutableIntStateOf(values.indexOfLast { it != 0L }.coerceAtLeast(0)) }
    val part = series.periods[periods[cursor]]
    val total = series.periods[periods.first().take(4)]
    val average = (total?.amount ?: 0L) / max(1, total?.rows?.size ?: 0)
    CardBox {
        Column(Modifier.padding(horizontal = 8.dp, vertical = 4.dp)) {
            Row(Modifier.fillMaxWidth().height(44.dp).hit(enabled = part != null) { open(part, periods[cursor]) },
                verticalAlignment = Alignment.CenterVertically) {
                AmountText("笔均 " + money(average), 13, c.muted, Medium, Modifier.weight(1f))
                AmountText("${cursor + 1}月 · ${money(values[cursor])}" + if (part == null) "" else " ›",
                    14, c.ink, Semi, Modifier.weight(1.25f), TextAlign.End)
            }
            BoxWithConstraints(Modifier.fillMaxWidth().height(176.dp).plotInput(values, cursor, {
                (it * 12).toInt().coerceIn(0, 11)
            }) { cursor = it }) {
                val w = maxWidth
                val scale = remember(values, w) { BarScale(w.value.toDouble(), 116.0, 12,
                    min(0L, values.min()), max(0L, values.max())) }
                val frames = remember(scale) { values.mapIndexed(scale::bar) }
                Canvas(Modifier.fillMaxSize()) {
                    val y = (scale.zero + 26).toFloat() * density
                    drawLine(c.line, Offset(0f, y), Offset(size.width, y), 1.dp.toPx())
                    for (i in frames.indices) {
                        val bar = frames[i]
                        val ink = if (values[i] == 0L) c.muted else if (income || values[i] < 0) c.income else c.tint
                        drawRoundRect(ink.copy(if (i == cursor) 1f else .53f),
                            Offset((bar.x - bar.width / 2).toFloat(), (bar.y - 38).toFloat()) * density,
                            Size(bar.width.toFloat() * density, bar.height.toFloat() * density),
                            CornerRadius(5.dp.toPx()))
                    }
                }
                for (i in frames.indices) {
                    val slot = Modifier.offset(x = w / 12 * i + 1.dp).width(w / 12 - 2.dp)
                    val color = if (i == cursor) c.tint else c.muted
                    AmountText(shortBar(values[i], true, false), 11, color, Medium,
                        slot.offset(y = (frames[i].y - 61).dp), TextAlign.Center)
                    Box(slot.offset(y = 148.dp).height(24.dp)
                        .background(if (i == cursor) c.soft else Color.Transparent, round(8)),
                        contentAlignment = Alignment.Center) { FitLabel("${i + 1}月", 11, color, Semi) }
                }
            }
        }
    }
}

@Composable
internal fun Modifier.plotInput(key: Any, selected: Int, index: (Float) -> Int, set: (Int) -> Unit): Modifier {
    val view = LocalView.current
    val current by rememberUpdatedState(selected)
    val choose by rememberUpdatedState(set)
    val lookup by rememberUpdatedState(index)
    val active = rz.foreground && LocalWindowInfo.current.isWindowFocused && rz.navigation.top === LocalRoute.current
    return reserveReturn(edgeAllowed = true).pointerInput(key, active) {
        if (!active) return@pointerInput
        awaitEachGesture {
            val down = awaitFirstDown(false)
            val start = current
            var previous = start
            var dragging = false
            var committed = false
            try {
                while (true) {
                    val e = awaitPointerEvent().changes.singleOrNull() ?: break
                    if (e.isConsumed || e.id != down.id) break
                    val delta = e.position - down.position
                    if (!dragging && delta.getDistance() > viewConfiguration.touchSlop) {
                        if (abs(delta.x) <= 1.3 * abs(delta.y)) break
                        dragging = true
                    }
                    if (dragging || !e.pressed) {
                        e.consume()
                        val next = lookup(e.position.x / size.width.coerceAtLeast(1))
                        if (previous != next) {
                            choose(next)
                            previous = next
                            view.pulse()
                        }
                        if (!e.pressed) { committed = true; break }
                    }
                }
            } finally {
                if (!committed && previous != start) choose(start)
            }
        }
    }
}
