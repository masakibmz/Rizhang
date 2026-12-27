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
import androidx.compose.ui.input.pointer.PointerEventPass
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
    var cursor by rememberSaveable(s.day) { mutableStateOf(s.day.toString()) }
    val reportDay = LocalDate.parse(cursor)
    val ym = YearMonth.from(reportDay)
    val period = if (annual) ym.year.toString() else ym.toString()
    val rows = remember(b, period) { b.period(period) }
    val totals = remember(rows) { rows.sumBills() }
    val prev = if (annual) (ym.year - 1).toString() else ym.minusMonths(1).toString()
    val before = remember(b, prev) { b.period(prev).takeIf { it.isNotEmpty() }?.sumBills() }
    val parts = remember(rows, income) { s.groups(rows, income) }
    val selected = parts.find { it.name == focus }
    val total = parts.sumOf { maxOf(0L, it.cents) }
    val allBills = remember(parts) { parts.flatMap { it.bills } }
    val filtered = selected?.bills ?: allBills
    val o = if (income) "收入" else "支出"
    val key = if (annual) "全年" else "本月"
    val title = if (annual) "${ym.year}年" else "${ym.year}年${ym.monthValue}月"
    val scroll = rememberScrollState()
    val kindColor = if (income) c.income else c.expense
    fun move(step: Int) {
        cursor =
            (if (annual) reportDay.plusYears(step.toLong())
                else reportDay.plusMonths(step.toLong()))
                .toString()
    }
    Column(Modifier.fillMaxSize().swipePeriod(period, ::move)) {
        Header(
            title,
            yearOnly = annual,
            shownDay = reportDay,
            onDate = {
                cursor = it.toString()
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
                    .hit { cursor = today() }
                    .padding(horizontal = 4.dp, vertical = 9.dp),
                TextAlign.Center,
            )
            IconTap("ChevronRight", "下一期", size = 20) { move(1) }
            Space(5)
            Segments(listOf("按月", "按年"), if (annual) 1 else 0, Modifier.weight(1f)) {
                annual = it == 1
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
            ReportGraph(
                ym,
                annual,
                income,
                bars,
                parts,
                focus,
                if (income) totals.income else totals.expense,
                { cursor = it.dayClamped(reportDay.dayOfMonth).toString() },
                { focus = it },
            ) {
                s.showList(selected?.name ?: "$key$o", filtered, selected?.name.orEmpty(), income)
            }
            Gap(11)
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
                            Row(
                                Modifier.height(21.dp),
                                verticalAlignment = Alignment.CenterVertically,
                            ) {
                                FitLabel(name, 13, c.muted, Medium)
                                if (before != null && i < 2 && rows.isNotEmpty() && !b.hidden) {
                                    Space(4)
                                    val ink =
                                        if (delta == 0L) c.muted
                                        else if (delta > 0) c.income else c.expense
                                    AmountText(
                                        if (delta == 0L) "持平"
                                        else (if (delta < 0) "▼ " else "▲ ") + compact(abs(delta)),
                                        11,
                                        ink,
                                        Medium,
                                        Modifier.background(ink.copy(.1f), round(7))
                                            .padding(horizontal = 3.dp, vertical = 1.dp),
                                    )
                                }
                            }
                            Gap(3)
                            RollingAmount(values[i], 16, color, center = true)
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
                            RollingAmount(abs(left), 17, if (left < 0) c.red else c.ink)
                        }
                        if (!b.hidden) {
                            Gap(9)
                            Progress(totals.budget, b.budget, if (left < 0) c.red else c.tint)
                        }
                    }
                }
                Gap(6)
            }
            ReportPanels(selected?.name) { name ->
                val group = parts.firstOrNull { it.name == name }
                val shown = group?.bills ?: allBills
                Section(group?.let { it.name + "明细" } ?: "${o}分类", "收支趋势  ›") {
                    s.open(
                        "trend",
                        item =
                            ListFilter(
                                "趋势",
                                parent = group?.name ?: parts.firstOrNull()?.name.orEmpty(),
                                income = income,
                            ),
                    )
                }
                if (group == null) {
                    CardBox {
                        if (parts.isEmpty()) Placeholder("本期暂无$o", "记账后可在这里查看分类占比", "ChartPie")
                        for (part in parts) {
                            val percent =
                                if (total > 0 && part.cents > 0) part.cents.toFloat() / total
                                else 0f
                            Row(
                                Modifier.fillMaxWidth()
                                    .hit { focus = if (focus == part.name) "" else part.name }
                                    .padding(
                                        start = 14.dp,
                                        top = 10.dp,
                                        bottom = 10.dp,
                                        end = 3.dp,
                                    ),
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
                                Amount(
                                    part.cents,
                                    16,
                                    kindColor,
                                    Modifier.weight(1.1f),
                                    TextAlign.End,
                                )
                                IconTap(
                                    "ChevronRight",
                                    "查看${part.name}明细",
                                    ink = c.muted,
                                    size = 17,
                                ) {
                                    s.showList(part.name, part.bills, part.name, income)
                                }
                            }
                        }
                    }
                } else
                    Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                        FitLabel(
                            "全部分类",
                            15,
                            pal.tint,
                            Medium,
                            Modifier.weight(1f).hit { focus = "" }.padding(12.dp),
                        )
                        RollingAmount(group.cents, 17, kindColor)
                    }
                Gap()
                Section(group?.name ?: "本期明细", "全部 ${shown.size} 笔  ›") {
                    s.showList(title, shown, group?.name.orEmpty(), income)
                }
                if (shown.isNotEmpty())
                    CardBox {
                        shown.sortedByDescending { it.date }.take(12).forEach { BillRow(it) }
                    }
            }
            Spacer(
                Modifier.height(
                    94.dp + WindowInsets.navigationBars.asPaddingValues().calculateBottomPadding()
                )
            )
        }
    }
}

// Animate the rank and the filtered bills as a unit. Replacing only the rows first
// changes the scroll range on the tap frame and kicks the last visible bill.
@Composable
private fun ReportPanels(selected: String?, content: @Composable (String?) -> Unit) {
    val level = motion
    val duration = level.ms(Motion.focus)
    val distance = with(LocalDensity.current) { if (level.full) 12.dp.roundToPx() else 0 }
    AnimatedContent(
        targetState = selected,
        contentKey = { it != null },
        transitionSpec = {
            val shift = if (targetState != null) distance else -distance
            // Fade through so the two panels never draw different prices over one another.
            val swap = duration / 3
            (fadeIn(tween(duration - swap, delayMillis = swap, easing = LinearOutSlowInEasing)) +
                    slideInVertically(tween(duration)) { shift })
                .togetherWith(
                    fadeOut(tween(swap, easing = FastOutLinearInEasing)) +
                        slideOutVertically(tween(duration)) { -shift }
                )
                .using(SizeTransform { _, _ -> tween(if (level.full) duration else 0) })
        },
        label = "报表分类明细",
    ) { name ->
        val input =
            if (name == selected) Modifier
            else
                Modifier.clearAndSetSemantics {}
                    .pointerInput(Unit) {
                        awaitEachGesture {
                            awaitFirstDown(false, PointerEventPass.Initial).consume()
                        }
                    }
        Column(Modifier.fillMaxWidth().then(input)) { content(name) }
    }
}

private fun Long?.orZero() = this ?: 0L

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
                tiles = true,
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
    val low = remember(points) { points.minOf { it.second } }
    val high = remember(points) { points.maxOf { it.second } }
    val view = LocalView.current
    LaunchedEffect(selected) { view.pulse() }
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
                RollingAmount(current.second, 36, duration = Motion.tap)
                val diff = current.second - points.first().second
                AmountText(
                    "较期初  " + (if (diff > 0) "+" else "") + money(diff),
                    14,
                    if (diff >= 0) c.income else c.expense,
                    Medium,
                )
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
                    val trace =
                        remember(points, low, high, c) {
                            Modifier.drawWithCache {
                                fun spot(i: Int) =
                                    Offset(
                                        size.width * i / points.lastIndex,
                                        if (high == low) size.height / 2
                                        else
                                            size.height * (high - points[i].second).toFloat() /
                                                (high - low),
                                    )
                                val path = Path()
                                var previous = spot(0)
                                path.moveTo(previous.x, previous.y)
                                for (i in 1..points.lastIndex) {
                                    if (
                                        i < points.lastIndex &&
                                            points[i].second == points[i - 1].second
                                    )
                                        continue
                                    val p = spot(i)
                                    path.lineTo(p.x, previous.y)
                                    path.lineTo(p.x, p.y)
                                    previous = p
                                }
                                val fill =
                                    Path().apply {
                                        addPath(path)
                                        lineTo(size.width, size.height)
                                        lineTo(0f, size.height)
                                        close()
                                    }
                                val brush =
                                    Brush.verticalGradient(
                                        listOf(c.tint.copy(.20f), c.tint.copy(.01f))
                                    )
                                onDrawBehind {
                                    for (i in 0..4) drawLine(
                                        c.line,
                                        Offset(0f, size.height * i / 4),
                                        Offset(size.width, size.height * i / 4),
                                        .7.dp.toPx(),
                                    )
                                    drawPath(fill, brush)
                                    drawPath(
                                        path,
                                        c.tint,
                                        style = Stroke(width = 2.dp.toPx(), join = StrokeJoin.Round),
                                    )
                                }
                            }
                        }
                    Canvas(
                        Modifier.fillMaxSize()
                            .padding(start = 70.dp, top = 8.dp, end = 5.dp, bottom = 8.dp)
                            .then(trace)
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
                Gap()
                Row {
                    Column(Modifier.weight(1f)) {
                        T("区间最低", 13, c.muted)
                        Amount(low, 17)
                    }
                    Column(Modifier.weight(1f), horizontalAlignment = Alignment.End) {
                        T("区间最高", 13, c.muted)
                        Amount(high, 17)
                    }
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
