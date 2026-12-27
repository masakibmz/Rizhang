package app.shizhang.pocketledger

import androidx.compose.animation.*
import androidx.compose.animation.core.*
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.shape.*
import androidx.compose.foundation.text.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.*
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.input.*
import androidx.compose.ui.text.style.*
import androidx.compose.ui.unit.*
import java.time.*
import java.util.Locale
import kotlin.math.*
import kotlinx.coroutines.*

data class GroupSum(val name: String, val cents: Long, val bills: List<Bill>, val color: Color)

fun Bill.categoryKey() = category.ifBlank { type }

fun Bill.reportValue(income: Boolean) = if (income) income() else expense()

fun RzState.groups(rows: List<Bill>, income: Boolean): List<GroupSum> {
    val palette = library.getJSONArray("dialPalette")
    val order = library.dict("dialOrder")
    return rows
        .filter { it.reportValue(income) != 0L }
        .groupBy { it.categoryKey() }
        .map { (name, items) ->
            val index = order.optInt(standard(name), 1000 + name.first().code) % palette.length()
            GroupSum(
                name,
                items.sumOf { it.reportValue(income) },
                items,
                rgb(palette.getInt(index)),
            )
        }
        .sortedByDescending { it.cents }
}

fun RzState.showList(
    title: String,
    rows: List<Bill>,
    parent: String = "",
    income: Boolean = false,
) {
    open(
        "list",
        item = ListFilter(title, rows.map { it.id }.toSet(), parent = parent, income = income),
    )
}

@Composable
fun ReportScreen() {
    val s = rz
    val b = bk
    val c = pal
    var annual by rememberSaveable { mutableStateOf(false) }
    var bars by rememberSaveable { mutableStateOf(false) }
    var income by rememberSaveable { mutableStateOf(false) }
    var focus by rememberSaveable { mutableStateOf("") }
    val ym = YearMonth.from(s.day)
    val period = if (annual) ym.year.toString() else ym.toString()
    val rows = remember(b, period) { b.period(period) }
    val totals = remember(rows) { rows.sumBills() }
    val prev = if (annual) (ym.year - 1).toString() else ym.minusMonths(1).toString()
    val before = remember(b, prev) { b.period(prev).takeIf { it.isNotEmpty() }?.sumBills() }
    val parts = remember(rows, income) { s.groups(rows, income) }
    val selected = parts.find { it.name == focus }
    val total = parts.sumOf { maxOf(0L, it.cents) }
    val filtered = selected?.bills ?: parts.flatMap { it.bills }
    val o = if (income) "收入" else "支出"
    val key = if (annual) "全年" else "本月"
    val title = if (annual) "${ym.year}年" else "${ym.year}年${ym.monthValue}月"
    val scroll = rememberScrollState()
    val kindColor = if (income) c.income else c.expense
    fun move(step: Int) {
        s.day = if (annual) s.day.plusYears(step.toLong()) else s.day.plusMonths(step.toLong())
    }
    Column(Modifier.fillMaxSize().swipePeriod(period, ::move)) {
        Header(
            title,
            yearOnly = annual,
            onDate = {
                s.day = it
                focus = ""
            },
        )
        Row(
            Modifier.fillMaxWidth().padding(horizontal = 13.dp).height(50.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            IconTap("ChevronLeft", "上一期", size = 20) { move(-1) }
            FitLabel(
                if (annual) "今年" else "本月",
                14,
                c.tint,
                Semi,
                Modifier.width(40.dp)
                    .hit { s.day = LocalDate.now() }
                    .padding(horizontal = 4.dp, vertical = 9.dp),
                TextAlign.Center,
            )
            IconTap("ChevronRight", "下一期", size = 20) { move(1) }
            Space(5)
            Segments(listOf("按月", "按年"), if (annual) 1 else 0, Modifier.weight(1f)) {
                annual = it == 1
                focus = ""
            }
            Space(10)
            Segments(
                listOf("ChartPie", "ChartColumn"),
                if (bars) 1 else 0,
                Modifier.width(87.dp),
                icons = true,
            ) {
                bars = it == 1
            }
        }
        Column(
            Modifier.fillMaxWidth().weight(1f).verticalScroll(scroll).padding(horizontal = 18.dp)
        ) {
            Crossfade(
                bars,
                animationSpec = tween(if (b.raw.optInt("androidMotion") == 2) 0 else 310),
                label = "统计图",
            ) { columns ->
                BoxWithConstraints(Modifier.fillMaxWidth()) {
                    val h = minOf(300.dp, maxWidth * .80f)
                    if (columns) BarChart(ym, annual, income, focus, h)
                    else {
                        val active = parts.filter { it.cents > 0 }
                        var progress by remember { mutableFloatStateOf(1f) }
                        var lastChart by rememberSaveable { mutableStateOf("") }
                        LaunchedEffect(period, income) {
                            if (lastChart == "$period/$income") return@LaunchedEffect
                            lastChart = "$period/$income"
                            progress = if (b.raw.optInt("androidMotion") == 2) 1f else 0f
                            if (progress == 0f)
                                animate(0f, 1f, animationSpec = tween(420)) { v, _ -> progress = v }
                        }
                        val current =
                            selected?.cents ?: if (income) totals.income else totals.expense
                        Box(
                            Modifier.fillMaxWidth().height(h),
                            contentAlignment = Alignment.Center,
                        ) {
                            Canvas(
                                Modifier.fillMaxSize().pointerInput(parts, focus) {
                                    detectTapGestures { point ->
                                        val delta =
                                            point - Offset(size.width / 2f, size.height / 2f)
                                        val dist = delta.getDistance()
                                        if (
                                            dist in size.height * .27f..size.height * .49f &&
                                                total > 0
                                        ) {
                                            var fraction =
                                                ((atan2(delta.y, delta.x) * 180f / PI + 450) %
                                                    360) / 360
                                            val hit =
                                                active.firstOrNull {
                                                    fraction -= it.cents.toDouble() / total
                                                    fraction <= 0
                                                }
                                            focus =
                                                if (focus == hit?.name) "" else hit?.name.orEmpty()
                                        } else focus = ""
                                    }
                                }
                            ) {
                                val d = size.height * .73f
                                val band = size.height * .132f
                                val start = Offset((size.width - d) / 2, (size.height - d) / 2)
                                drawCircle(c.line.copy(alpha = .13f), d / 2, style = Stroke(band))
                                var angle = -90f
                                for (piece in active) {
                                    val sweep = 360f * piece.cents / total * progress
                                    val gap = if (active.size > 1) minOf(1.4f, sweep * .09f) else 0f
                                    val emphasis = selected == null || selected == piece
                                    drawArc(
                                        piece.color.copy(alpha = if (emphasis) 1f else .28f),
                                        angle + gap / 2,
                                        (sweep - gap).coerceAtLeast(0f),
                                        false,
                                        start,
                                        Size(d, d),
                                        style =
                                            Stroke(if (selected == piece) band * 1.15f else band),
                                    )
                                    angle += sweep
                                }
                            }
                            Column(
                                Modifier.width(h * .54f)
                                    .hit {
                                        s.showList(
                                            selected?.name ?: "$key$o",
                                            filtered,
                                            selected?.name.orEmpty(),
                                            income,
                                        )
                                    }
                                    .padding(vertical = 12.dp),
                                horizontalAlignment = Alignment.CenterHorizontally,
                            ) {
                                T(selected?.name ?: "$key$o", 14, c.muted, Medium)
                                Gap(5)
                                Amount(
                                    current,
                                    25,
                                    if (active.isEmpty()) c.ink else kindColor,
                                    align = TextAlign.Center,
                                )
                                Gap(5)
                                val percent =
                                    if (selected != null && total > 0 && !b.hidden)
                                        String.format(
                                            Locale.ROOT,
                                            "%.1f%% · ",
                                            current * 100.0 / total,
                                        )
                                    else ""
                                T(
                                    if (filtered.isEmpty()) "暂无记录"
                                    else percent + "${filtered.size} 笔",
                                    13,
                                    c.muted,
                                )
                            }
                            if (selected != null)
                                IconTap(
                                    "CircleX",
                                    "清除选择",
                                    Modifier.align(Alignment.BottomEnd),
                                    ink = c.muted,
                                ) {
                                    focus = ""
                                }
                        }
                    }
                }
            }
            CardBox(fill = c.soft) {
                Row(Modifier.padding(5.dp)) {
                    val values = listOf(totals.expense, totals.income, totals.net)
                    listOf("支出", "收入", "结余").forEachIndexed { i, name ->
                        val on = i == if (income) 1 else 0
                        Column(
                            Modifier.weight(1f)
                                .height(65.dp)
                                .clip(round(17))
                                .background(if (on) c.paper else Color.Transparent)
                                .hit(name) {
                                    if (i == 2) s.showList("${title}明细", rows)
                                    else {
                                        income = i == 1
                                        focus = ""
                                    }
                                }
                                .padding(horizontal = 4.dp),
                            horizontalAlignment = Alignment.CenterHorizontally,
                            verticalArrangement = Arrangement.Center,
                        ) {
                            val color =
                                when (i) {
                                    0 -> c.expense
                                    1 -> c.income
                                    else -> c.ink
                                }
                            val delta =
                                values[i] -
                                    (if (i == 0) before?.expense else before?.income).orZero()
                            FitLabel(
                                name +
                                    if (before != null && i < 2 && rows.isNotEmpty() && !b.hidden)
                                        when {
                                            delta > 0 -> " ▲"
                                            delta < 0 -> " ▼"
                                            else -> " · 持平"
                                        }
                                    else "",
                                13,
                                c.muted,
                                Medium,
                            )
                            Gap(3)
                            Amount(values[i], 16, color, align = TextAlign.Center)
                        }
                    }
                }
            }
            Gap()
            if (!annual && b.budget > 0) {
                val left = b.budget - totals.budget
                CardBox(Modifier.hit { s.budgetDialog() }) {
                    Column(Modifier.padding(15.dp)) {
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            T(
                                if (left < 0 && !b.hidden) "超出月度预算" else "本月预算剩余",
                                14,
                                c.muted,
                                modifier = Modifier.weight(1f),
                            )
                            Amount(abs(left), 17, if (left < 0) c.red else c.ink)
                        }
                        if (!b.hidden) {
                            Gap(9)
                            Progress(totals.budget, b.budget, if (left < 0) c.red else c.tint)
                        }
                    }
                }
                Gap(6)
            }
            Section("${o}分类", "收支趋势  ›") {
                s.open(
                    "trend",
                    item =
                        ListFilter(
                            "趋势",
                            parent = selected?.name ?: parts.firstOrNull()?.name.orEmpty(),
                            income = income,
                        ),
                )
            }
            CardBox {
                if (parts.isEmpty()) Placeholder("本期暂无$o", "记账后可在这里查看分类占比", "ChartPie")
                for (part in parts) {
                    val percent =
                        if (total > 0 && part.cents > 0) part.cents.toFloat() / total else 0f
                    Row(
                        Modifier.fillMaxWidth()
                            .hit { focus = if (focus == part.name) "" else part.name }
                            .background(if (selected == part) c.soft else Color.Transparent)
                            .padding(start = 14.dp, top = 10.dp, bottom = 10.dp, end = 3.dp),
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        Tile(part.name, 37)
                        Space(11)
                        Column(Modifier.weight(1f)) {
                            Row(verticalAlignment = Alignment.CenterVertically) {
                                T(
                                    b.categoryName(o, "", part.name),
                                    16,
                                    c.ink,
                                    Semi,
                                    Modifier.weight(1f),
                                )
                                if (!b.hidden)
                                    T(
                                        String.format(Locale.ROOT, "%.1f%%", percent * 100),
                                        12,
                                        c.muted,
                                    )
                            }
                            Gap(5)
                            if (!b.hidden) Progress(part.cents, total, part.color)
                        }
                        Space(10)
                        Amount(part.cents, 16, kindColor, Modifier.weight(1.1f), TextAlign.End)
                        IconTap("ChevronRight", "查看${part.name}明细", ink = c.muted, size = 17) {
                            s.showList(part.name, part.bills, part.name, income)
                        }
                    }
                }
            }
            Gap()
            Section(selected?.name ?: "本期明细", "全部 ${filtered.size} 笔  ›") {
                s.showList(title, filtered, selected?.name.orEmpty(), income)
            }
            if (filtered.isNotEmpty())
                CardBox { filtered.sortedByDescending { it.date }.take(12).forEach { BillRow(it) } }
            Spacer(
                Modifier.height(
                    94.dp + WindowInsets.navigationBars.asPaddingValues().calculateBottomPadding()
                )
            )
        }
    }
}

private fun Long?.orZero() = this ?: 0L

@Composable
private fun BarChart(ym: YearMonth, annual: Boolean, income: Boolean, focus: String, height: Dp) {
    val s = rz
    val b = bk
    val c = pal
    val periods =
        remember(ym, annual) {
            if (annual) (1..12).map { YearMonth.of(ym.year, it) }
            else (5 downTo 0).map { ym.minusMonths(it.toLong()) }
        }
    val groups =
        remember(periods, b, income, focus) {
            periods.map { p ->
                s.groups(b.period(p.toString()), income).filter {
                    focus.isEmpty() || it.name == focus
                }
            }
        }
    val numbers = groups.map { it.sumOf { g -> g.cents } }
    val max = numbers.maxOfOrNull { abs(it) }?.coerceAtLeast(1) ?: 1L
    var cursor by rememberSaveable(ym, annual) { mutableStateOf(ym.toString()) }
    val selected =
        periods.indexOfFirst { it.toString() == cursor }.takeIf { it >= 0 } ?: periods.indexOf(ym)
    val graphH = height - 74.dp
    var growth by remember { mutableFloatStateOf(1f) }
    var lastBars by rememberSaveable { mutableStateOf("") }
    LaunchedEffect(groups) {
        val chart = "$ym/$annual/$income/$focus"
        if (lastBars == chart) return@LaunchedEffect
        lastBars = chart
        if (b.raw.optInt("androidMotion") == 2) growth = 1f
        else animate(0f, 1f, animationSpec = tween(300)) { v, _ -> growth = v }
    }
    Column(Modifier.fillMaxWidth().height(height)) {
        Row(Modifier.height(44.dp), verticalAlignment = Alignment.CenterVertically) {
            T(if (annual) "${ym.year}年" else "近六个月", 16, c.ink, Semi, Modifier.weight(1f))
            T(
                "${periods[selected].monthValue}月 · " +
                    focus.ifBlank { if (income) "收入" else "支出" } +
                    "  ",
                13,
                c.muted,
                modifier = Modifier.weight(1f, false),
            )
            Amount(numbers[selected], 15)
        }
        Row(
            Modifier.fillMaxWidth().weight(1f).pointerInput(periods) {
                detectHorizontalDragGestures { change, _ ->
                    val index =
                        (change.position.x / size.width.coerceAtLeast(1) * periods.size)
                            .toInt()
                            .coerceIn(periods.indices)
                    cursor = periods[index].toString()
                    change.consume()
                }
            }
        ) {
            periods.forEachIndexed { index, period ->
                val n = numbers[index]
                val fraction = abs(n.toFloat()) / max
                val segments = groups[index].filter { it.cents > 0 }
                val total = segments.sumOf { it.cents }.coerceAtLeast(1)
                val active = selected == index
                Column(
                    Modifier.weight(1f)
                        .fillMaxHeight()
                        .clip(round(8))
                        .background(if (active) c.soft else Color.Transparent)
                        .hit {
                            if (selected == index)
                                s.showList(
                                    period.toString(),
                                    groups[index].flatMap { it.bills },
                                    focus,
                                    income,
                                )
                            else cursor = period.toString()
                        },
                    horizontalAlignment = Alignment.CenterHorizontally,
                    verticalArrangement = Arrangement.Bottom,
                ) {
                    if (!b.hidden && n != 0L)
                        AmountText(compact(n), if (annual) 9 else 11, c.ink, Semi)
                    Gap(5)
                    Box(
                        Modifier.fillMaxWidth(.52f)
                            .height(maxOf(2.dp, (graphH - 20.dp) * fraction * growth))
                            .clip(round(6))
                            .background(if (n < 0) c.red else c.line)
                    ) {
                        Canvas(Modifier.fillMaxSize()) {
                            var y = size.height
                            for (piece in segments) {
                                val h = size.height * piece.cents / total
                                drawRect(piece.color, Offset(0f, y - h), Size(size.width, h))
                                y -= h
                            }
                        }
                    }
                    Gap(7)
                    T(
                        "${period.monthValue}月",
                        if (annual) 10 else 12,
                        if (active) c.tint else c.muted,
                        Medium,
                    )
                    Gap(7)
                }
            }
        }
    }
}

@Composable
fun CategoryTrend(filter: ListFilter?) {
    val b = bk
    val s = rz
    var income by rememberPage("income") { mutableStateOf(filter?.income == true) }
    var yearly by rememberPage("yearly") { mutableStateOf(false) }
    var year by rememberPage("year") { mutableIntStateOf(s.day.year) }
    val kind = if (income) "收入" else "支出"
    val all = remember(b, income) { b.rows.filter { it.reportValue(income) != 0L } }
    val groups =
        remember(all, kind) { (all.map { it.categoryKey() } + s.categoryOptions(kind)).distinct() }
    var category by
        rememberPage("category") {
            mutableStateOf(
                filter?.parent?.takeIf { it in groups } ?: groups.firstOrNull().orEmpty()
            )
        }
    val children =
        (all.filter { it.categoryKey() == category }.map { it.sub }.filter { it.isNotEmpty() } +
                s.categoryOptions(kind, category))
            .distinct()
    var child by
        rememberPage("child") { mutableStateOf(filter?.query?.takeIf { it in children } ?: "") }
    val filtered =
        all.filter {
            it.categoryKey() == category &&
                (child.isBlank() || child == it.sub || child == "无二级分类" && it.sub.isBlank())
        }
    val years =
        (b.rows.map { it.date.take(4).toInt() } + year + LocalDate.now().year)
            .distinct()
            .sortedDescending()
    val periods =
        if (yearly) years.map { it.toString() }
        else (1..12).map { YearMonth.of(year, it).toString() }
    val groupsByDate = filtered.groupBy { it.date.take(if (yearly) 4 else 7) }
    val totals = periods.map { p -> groupsByDate[p].orEmpty().sumOf { it.reportValue(income) } }
    val high = totals.maxOfOrNull { abs(it) }?.coerceAtLeast(1) ?: 1L
    val tint = if (income) pal.income else pal.expense
    fun pick(second: Boolean) {
        val list = if (second) listOf("", "无二级分类") + children else groups
        s.choose(
            Choice(
                if (second) "二级分类" else "$kind 分类",
                list,
                if (second) child else category,
                show = {
                    if (it.isEmpty()) "全部细项"
                    else b.categoryName(kind, if (second) category else "", it)
                },
                mark = { it },
            ) {
                if (second) child = it
                else {
                    category = it
                    child = ""
                }
            }
        )
    }
    SheetPage("收支趋势") {
        Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
            Segments(listOf("支出", "收入"), if (income) 1 else 0, Modifier.weight(1f)) {
                income = it == 1
                category =
                    b.rows.firstOrNull { r -> r.reportValue(income) != 0L }?.categoryKey()
                        ?: s.categoryOptions(if (income) "收入" else "支出").firstOrNull().orEmpty()
                child = ""
            }
            Segments(listOf("按月", "按年"), if (yearly) 1 else 0, Modifier.weight(1f)) {
                yearly = it == 1
            }
        }
        Gap()
        Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
            for (i in 0..1) CardBox(Modifier.weight(1f).hit { pick(i == 1) }) {
                Column(Modifier.padding(13.dp)) {
                    T(if (i == 0) "一级分类" else "二级分类", 12, pal.muted)
                    Gap(4)
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        val title =
                            if (i == 0) b.categoryName(kind, "", category)
                            else if (child == "") "全部细项" else b.categoryName(kind, category, child)
                        T(title, 16, pal.ink, Semi, Modifier.weight(1f))
                        Glyph("ChevronDown", 16, pal.muted)
                    }
                }
            }
        }
        Gap()
        CardBox {
            if (!yearly)
                Row(
                    Modifier.fillMaxWidth(),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.Center,
                ) {
                    IconTap("ChevronLeft", "上一年", size = 18) { if (year > 1) year-- }
                    T(
                        "${year}年",
                        16,
                        pal.tint,
                        Semi,
                        Modifier.hit {
                                s.choose(
                                    Choice("选择年份", years.map { it.toString() }, year.toString()) {
                                        year = it.toInt()
                                    }
                                )
                            }
                            .padding(12.dp),
                    )
                    IconTap("ChevronRight", "下一年", size = 18) { if (year < 9999) year++ }
                }
            val included = filtered.filter { yearly || it.date.startsWith(year.toString()) }
            Column(Modifier.fillMaxWidth().hit { s.showList("分类明细", included) }.padding(16.dp)) {
                T((if (yearly) "历年" else "全年") + kind + "  ·  ${included.size} 笔", 14, pal.muted)
                Amount(totals.sum(), 29, tint)
            }
            periods.forEachIndexed { i, p ->
                val lines = groupsByDate[p].orEmpty()
                val value = totals[i]
                Line()
                Row(
                    Modifier.fillMaxWidth()
                        .height(58.dp)
                        .hit {
                            if (yearly) {
                                year = p.toInt()
                                yearly = false
                            } else if (lines.isNotEmpty()) s.showList(p, lines)
                        }
                        .padding(horizontal = 14.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    T(
                        if (yearly) "${p}年" else "${i+1}月",
                        14,
                        pal.ink,
                        Semi,
                        Modifier.width(if (yearly) 64.dp else 41.dp),
                    )
                    T("${lines.size} 笔", 12, pal.muted, modifier = Modifier.width(45.dp))
                    Box(Modifier.weight(1f)) {
                        if (!b.hidden)
                            Progress(abs(value), high, if (value < 0) pal.income else tint)
                    }
                    Space(8)
                    Amount(
                        value,
                        14,
                        if (value == 0L) pal.muted else tint,
                        Modifier.weight(1.7f),
                        TextAlign.End,
                    )
                }
            }
        }
    }
}

fun Book.worthSeries(account: String, days: Int): List<Pair<LocalDate, Long>> {
    val keys =
        if (account.isNotBlank()) listOf(account)
        else accounts.filter { it !in excluded && balance(it) != null }
    val end = LocalDate.now()
    val changes = mutableMapOf<LocalDate, Long>()
    val participants = keys.toSet()
    fun add(day: String, delta: Long) {
        val d = LocalDate.parse(day.take(10)).coerceAtMost(end)
        changes[d] = changes.getOrDefault(d, 0L) + delta
    }
    for (r in rows) {
        val delta =
            (if (r.from in participants) r.physicalFlow(r.from) else 0L) +
                (if (r.to != r.from && r.to in participants) r.physicalFlow(r.to) else 0L)
        if (delta != 0L) add(r.date, delta)
    }
    for (a in raw.objects("adjustments")) if (a.str("account") in participants)
        add(a.str("date"), a.long("delta"))
    val length =
        if (days == 0)
            java.time.temporal.ChronoUnit.DAYS.between(changes.keys.minOrNull() ?: end, end)
                .toInt()
                .coerceIn(1, 36524) + 1
        else days
    var value = keys.sumOf { balance(it) ?: 0L }
    return List(length) { n ->
            val day = end.minusDays(n.toLong())
            (day to value).also { value -= changes[day] ?: 0 }
        }
        .asReversed()
}

@Composable
fun WorthHistory(account: String) {
    val b = bk
    val s = rz
    val c = pal
    var range by rememberPage("range") { mutableIntStateOf(0) }
    val points =
        remember(account, range, b) { b.worthSeries(account, listOf(30, 90, 365, 0)[range]) }
    var selected by remember(points) { mutableIntStateOf(points.lastIndex) }
    val low = points.minOf { it.second }
    val high = points.maxOf { it.second }
    val current = points[selected]
    val involved =
        if (account == "") b.accounts.filter { b.balance(it) != null && it !in b.excluded }
        else listOfNotNull(account.takeIf { b.balance(it) != null })
    SheetPage(if (account.isEmpty()) "净资产走势" else "余额走势") {
        Segments(listOf("30 天", "90 天", "365 天", "全部"), range, Modifier.fillMaxWidth()) {
            range = it
        }
        Gap()
        if (b.hidden || involved.isEmpty()) {
            Placeholder(
                if (b.hidden) "金额已隐藏" else "还没有已填余额的账户",
                icon = if (b.hidden) "EyeOff" else "ChartSpline",
            )
            return@SheetPage
        }
        CardBox {
            Column(Modifier.padding(16.dp)) {
                T(current.first.toString(), 14, c.muted)
                Amount(current.second, 31)
                Gap()
                Box(Modifier.fillMaxWidth().height(246.dp)) {
                    Column(
                        Modifier.fillMaxHeight().width(70.dp),
                        verticalArrangement = Arrangement.SpaceBetween,
                    ) {
                        for (i in 0..4) AmountText(
                            compact(high - (high - low) * i / 4),
                            11,
                            c.muted,
                            Medium,
                        )
                    }
                    Canvas(
                        Modifier.fillMaxSize()
                            .padding(start = 70.dp, top = 8.dp, end = 5.dp, bottom = 8.dp)
                            .pointerInput(points) {
                                detectTapGestures {
                                    selected =
                                        (it.x / size.width.coerceAtLeast(1) * points.lastIndex)
                                            .roundToInt()
                                            .coerceIn(points.indices)
                                }
                            }
                            .pointerInput(points) {
                                detectHorizontalDragGestures { pointer, _ ->
                                    pointer.consume()
                                    selected =
                                        (pointer.position.x / size.width.coerceAtLeast(1) *
                                                points.lastIndex)
                                            .roundToInt()
                                            .coerceIn(points.indices)
                                }
                            }
                    ) {
                        fun point(i: Int) =
                            Offset(
                                size.width * i / points.lastIndex,
                                if (high == low) size.height / 2
                                else
                                    size.height * (high - points[i].second).toFloat() / (high - low),
                            )
                        for (i in 0..4) drawLine(
                            c.line,
                            Offset(0f, size.height * i / 4),
                            Offset(size.width, size.height * i / 4),
                            1.dp.toPx(),
                        )
                        val path = Path()
                        val every = maxOf(1, points.size / 1200)
                        for (i in points.indices step every) {
                            val p = point(i)
                            if (i == 0) path.moveTo(p.x, p.y) else path.lineTo(p.x, p.y)
                        }
                        val end = point(points.lastIndex)
                        path.lineTo(end.x, end.y)
                        drawPath(
                            path,
                            c.tint,
                            style = Stroke(width = 2.dp.toPx(), join = StrokeJoin.Round),
                        )
                        path.lineTo(size.width, size.height)
                        path.lineTo(0f, size.height)
                        path.close()
                        drawPath(
                            path,
                            Brush.verticalGradient(listOf(c.tint.copy(.20f), c.tint.copy(.01f))),
                        )
                        val p = point(selected)
                        drawLine(
                            c.tint.copy(.5f),
                            Offset(p.x, 0f),
                            Offset(p.x, size.height),
                            1.dp.toPx(),
                        )
                        drawCircle(c.tint, 5.dp.toPx(), p)
                        drawCircle(c.paper, 2.8.dp.toPx(), p)
                    }
                }
                Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
                    T(points.first().first.toString(), 11, c.muted)
                    T(points.last().first.toString(), 11, c.muted)
                }
            }
        }
        Gap()
        Section("计入账户")
        CardBox {
            for (key in involved) MoneyOption(b.accountName(key), money(b.balance(key) ?: 0L)) {
                s.open("accountInfo", key)
            }
        }
        Hint("按当前计入账户的实际余额与流水、校准记录回推日末余额。目标留存只计算一次。")
    }
}
