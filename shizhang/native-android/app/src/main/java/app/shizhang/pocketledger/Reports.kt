package app.shizhang.pocketledger

import androidx.compose.animation.*
import androidx.compose.animation.core.*
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.*
import androidx.compose.foundation.layout.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.input.pointer.*
import androidx.compose.ui.platform.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.*
import java.time.*
import java.util.Locale
import kotlin.math.*

fun RzState.showList(title: String, rows: List<Bill>, parent: String = "", income: Boolean = false,
    period: String? = null, sub: String? = null) {
    val include: ((Bill) -> Boolean)? = if (period == null) null else { row ->
        row.day.startsWith(period) && (parent.isEmpty() || row.categoryKey() == parent &&
            row.reportValue(income) != 0L && (sub == null || row.sub == sub))
    }
    open("list", item = ListFilter(title, if (include == null) rows.map { it.id }.toSet() else null,
        parent = parent, income = income, include = include))
}

@Composable
internal fun ReportEmpty(icon: String, title: String, hint: String, action: String, click: () -> Unit) {
    Column(Modifier.fillMaxWidth().height(148.dp).padding(horizontal = 12.dp),
        verticalArrangement = Arrangement.Center, horizontalAlignment = Alignment.CenterHorizontally) {
        Box(Modifier.height(36.dp), contentAlignment = Alignment.Center) { Glyph(icon, 25, pal.tint) }
        Box(Modifier.height(26.dp), contentAlignment = Alignment.Center) { FitLabel(title, 16, pal.ink, Semi) }
        Box(Modifier.height(22.dp), contentAlignment = Alignment.Center) { FitLabel(hint, 13, pal.muted) }
        Gap(4)
        Box(Modifier.width(max(112, action.length * 15 + 32).dp).height(44.dp).clip(round(14))
            .background(pal.soft).hit(action, style = PressStyle.Key, click = click),
            contentAlignment = Alignment.Center) { FitLabel(action, 15, pal.tint, Medium) }
    }
}

@Composable
fun ReportScreen() {
    val s = rz
    val b = bk
    val c = pal
    var annual by rememberSaveable { mutableStateOf(false) }
    var bars by rememberSaveable { mutableStateOf(false) }
    var income by rememberSaveable { mutableStateOf(false) }
    var anchor by rememberSaveable { mutableStateOf(s.day.toString()) }
    var cursor by rememberSaveable { mutableStateOf(anchor.take(7)) }
    var focus by rememberSaveable { mutableStateOf("") }
    var historyEnd by rememberSaveable { mutableStateOf(cursor) }
    val scroll = rememberScrollState()
    fun reset(date: LocalDate) {
        anchor = date.toString()
        cursor = anchor.take(7)
        historyEnd = cursor
        focus = ""
    }
    LaunchedEffect(s.day) { if (anchor != s.day.toString()) reset(s.day) }
    val ym = YearMonth.parse(cursor)
    val period = if (annual) cursor.take(4) else cursor
    fun go(next: YearMonth) {
        if (next.year !in 1..9999) return
        cursor = next.toString()
        historyEnd = reportEnd(next, YearMonth.parse(historyEnd), annual, reset = !bars).toString()
    }
    fun move(step: Int) {
        go(when {
            step == 0 -> YearMonth.now()
            annual -> ym.plusYears(step.toLong())
            else -> ym.plusMonths(step.toLong())
        })
    }
    fun pick() {
        if (annual) {
            val years = (b.months.keys.map { it.take(4) } + period + today().take(4)).distinct().sortedDescending()
            s.choose(Choice("选择年份", years, period, show = { "${it}年" }) { go(ym.withYear(it.toInt())) })
        } else s.chooseDay(if (YearMonth.from(s.day) == ym) s.day else ym.atDay(1), home = true) {
            if (s.day != it || YearMonth.from(it) != ym) reset(it)
            s.day = it
        }
    }
    val cache = remember(b, income) { ReportCache(b, s.library, income) }
    val end = reportEnd(ym, YearMonth.parse(historyEnd), annual)
    val window = remember(cache, end, annual) { cache.window(end, annual) }
    val active = window.dates.indexOf(ym)
    val data = window.year ?: window.months[active]
    val columns = remember(window, focus) { window.bars(focus) }
    val target = remember(data, columns, active, focus, b) {
        ReportTarget(data, columns, active, focus, b.budget, b.hidden)
    }
    val kind = if (income) "收入" else "支出"
    val scope = if (annual) "${period}年" else "本月"
    val title = if (annual) scope else "${ym.year}年${ym.monthValue}月"
    fun all() = s.showList(if (annual) "${scope}明细" else "$period 明细", data.rows)
    fun full() {
        if (focus.isNotEmpty()) {
            val name = b.categoryName(kind, "", focus)
            s.showList("${if (annual) scope else period} · $name", target.group?.bills.orEmpty(), focus, income, period)
        } else if (data.included.isNotEmpty()) s.showList("$scope$kind", data.included)
    }
    BoxWithConstraints(Modifier.fillMaxSize().background(c.bg)) {
        val width = maxWidth.value.toDouble()
        val layout = remember(width) { ReportLayout(width) }
        val segment = layout.segment.dp
        val graph = remember(width, annual) { ReportMotion(layout.plotWidth, layout.plotHeight, target, bars) }
        val level = motion
        val appear = remember { Animatable(1f) }
        var lastScope by remember { mutableStateOf(annual) }
        LaunchedEffect(annual, level) {
            if (lastScope != annual && level != Movement.Off) {
                lastScope = annual
                appear.snapTo(0f)
                appear.animateTo(1f, level.spec(Motion.settle))
            } else {
                lastScope = annual
                appear.snapTo(1f)
            }
        }
        Column {
            Row(Modifier.fillMaxWidth().height(Design.header).padding(horizontal = Design.inset),
                verticalAlignment = Alignment.CenterVertically) {
                FitLabel("统计", Design.title, c.ink, Heavy, Modifier.weight(1f))
                Segments(listOf("按月", "按年"), if (annual) 1 else 0, Modifier.width(segment)) {
                    if (annual != (it == 1)) { annual = it == 1; historyEnd = cursor }
                }
                Space()
                Segments(listOf("ChartPie", "ChartColumn"), if (bars) 1 else 0, Modifier.width(segment),
                    icons = true) { bars = it == 1 }
            }
            Column(Modifier.fillMaxWidth().weight(1f).verticalScroll(scroll).padding(horizontal = Design.inset)) {
                CardBox(Modifier.height(layout.cardHeight.dp)) {
                    Gap(3)
                    Row(Modifier.fillMaxWidth().height(44.dp).swipePeriod(period, ::move)
                        .padding(start = Design.inset, end = 4.dp), verticalAlignment = Alignment.CenterVertically) {
                        Row(Modifier.width((layout.nav - 20).coerceAtLeast(0.0).dp).fillMaxHeight()
                            .hit(if (annual) "选择年份" else "选择月份", click = ::pick),
                            verticalAlignment = Alignment.CenterVertically) {
                            FitLabel(title, 17, c.ink, Semi, Modifier.weight(1f, false))
                            Space(5)
                            Box(Modifier.width(16.dp), contentAlignment = Alignment.Center) { Glyph("ChevronDown", 11, c.muted) }
                        }
                        Space(4)
                        IconTap("ChevronLeft", if (annual) "上一年" else "上个月", ink = c.tint, size = 15) { move(-1) }
                        Box(Modifier.size(44.dp).hit(style = PressStyle.Key) { move(0) }, contentAlignment = Alignment.Center) {
                            FitLabel(if (annual) "今年" else "本月", 15, c.tint, Medium)
                        }
                        IconTap("ChevronRight", if (annual) "下一年" else "下个月", ink = c.tint, size = 15) { move(1) }
                    }
                    Box(Modifier.padding(horizontal = 8.dp).graphicsLayer {
                        alpha = .45f + .55f * appear.value
                        translationY = if (level.full) 4.dp.toPx() * (1 - appear.value) else 0f
                    }) {
                        ReportGraph(graph, target, window.dates, bars, ReportSelection(ym, focus), {
                            cursor = it.month.toString()
                            focus = it.focus
                        }, ::full)
                    }
                    Gap(5)
                }
                Gap()
                val prior = remember(b, period) {
                    val prev = if (annual) ym.minusYears(1).toString().take(4) else ym.minusMonths(1).toString()
                    if (data.rows.isEmpty() || b.hidden) null else b.period(prev).takeIf { it.isNotEmpty() }?.sumBills()
                }
                ReportSummary(graph, data, prior) {
                    if (it == 2) all() else { income = it == 1; focus = "" }
                }
                Gap()
                if (!annual && b.budget > 0) {
                    ReportBudget(graph, data.totals.budget)
                    Gap(10)
                }
                ReportPanels(data, focus, annual, ::all, ::full, { focus = "" }) { key ->
                    s.open("trend", cursor, ListFilter("收支趋势", parent = key, income = income))
                }
                Gap()
                CardBox(onClick = { s.open("worth") }) {
                    Row(Modifier.fillMaxWidth().height(52.dp).padding(horizontal = Design.inset),
                        verticalAlignment = Alignment.CenterVertically) {
                        Glyph("ChartSpline", 18, c.tint)
                        Space()
                        FitLabel("净资产趋势", 16, c.ink, Semi, Modifier.weight(1f))
                        Glyph("ChevronRight", 12, c.muted)
                    }
                }
                Spacer(Modifier.height(94.dp + WindowInsets.navigationBars.asPaddingValues().calculateBottomPadding()))
            }
        }
    }
}

@Composable
private fun ReportSummary(graph: ReportMotion, data: ReportData, prior: Totals?, choose: (Int) -> Unit) {
    val c = pal
    CardBox {
        Row(Modifier.fillMaxWidth().height(76.dp).padding(5.dp)) {
            listOf("支出", "收入", "结余").forEachIndexed { i, name ->
                val selected = i == if (data.income) 1 else 0
                val color = when (i) { 0 -> c.expense; 1 -> c.income; else -> c.ink }
                val surface = if (selected) Modifier.background(c.soft).border(1.dp, c.tint.copy(.48f), round(17))
                    else Modifier
                Column(Modifier.weight(1f).fillMaxHeight().clip(round(17)).then(surface).hit(name) { choose(i) },
                    horizontalAlignment = Alignment.CenterHorizontally) {
                    Gap(7)
                    Row(Modifier.height(20.dp).padding(horizontal = 2.dp), verticalAlignment = Alignment.CenterVertically) {
                        FitLabel(name, 13, c.muted, Medium)
                        if (i == 2) { Space(5); Glyph("ChevronRight", 11, c.muted) }
                        else if (prior != null) {
                            val delta = if (i == 0) data.totals.expense - prior.expense else data.totals.income - prior.income
                            val ink = when { delta > 0 -> c.income; delta < 0 -> c.expense; else -> c.muted }
                            Space(5)
                            BoxWithConstraints(Modifier.weight(1f, false)) {
                                val value = if (delta == 0L) "持平" else money(abs(delta)).removeSuffix(".00")
                                val text = if (abs(delta) >= 1_000_000 && value.length * 6 + 21 > maxWidth.value)
                                    compact(abs(delta)) else value
                                Row(Modifier.height(18.dp).background(ink.copy(if (c.dark) .15f else .085f), round(7))
                                    .padding(horizontal = 4.dp), verticalAlignment = Alignment.CenterVertically) {
                                    if (delta != 0L) FitLabel(if (delta > 0) "▲" else "▼", 8, ink, Semi, Modifier.width(11.dp))
                                    AmountText(text, 11, ink, Semi)
                                }
                            }
                        }
                    }
                    Gap(2)
                    Box(Modifier.fillMaxWidth().height(28.dp).padding(horizontal = 4.dp), contentAlignment = Alignment.Center) {
                        GraphAmount(graph, i + 1, 16, color, Modifier.fillMaxWidth())
                    }
                }
            }
        }
    }
}

@Composable
private fun ReportBudget(graph: ReportMotion, spent: Long) {
    val s = rz
    val b = bk
    val over = !b.hidden && spent > b.budget
    val progress by animateFloatAsState((spent.toFloat() / b.budget).coerceIn(0f, 1f),
        motion.spec(if (motion.full) Motion.settle else 0), label = "月预算")
    CardBox(onClick = { s.budgetDialog() }) {
        Box(Modifier.fillMaxWidth().height(64.dp).padding(horizontal = 14.dp)) {
            Row(Modifier.offset(y = 5.dp).height(32.dp), verticalAlignment = Alignment.CenterVertically) {
                FitLabel(if (over) "超出月度预算" else "本月预算剩余", 14, pal.muted, Semi, Modifier.weight(.41f))
                GraphAmount(graph, 4, 17, if (over) pal.red else pal.ink, Modifier.weight(.59f), TextAlign.End)
            }
            if (!b.hidden) Box(Modifier.offset(y = 44.dp).fillMaxWidth().height(6.dp)
                .background(pal.muted.copy(.14f), round(3))) {
                Box(Modifier.fillMaxWidth(progress.coerceIn(0f, 1f)).fillMaxHeight()
                    .background(if (over) pal.red else pal.tint, round(3)))
            }
        }
    }
}

private data class Panel(val data: ReportData, val key: String, val annual: Boolean)

@Composable
private fun ReportPanels(data: ReportData, focus: String, annual: Boolean, all: () -> Unit,
    full: () -> Unit, reset: () -> Unit, trend: (String) -> Unit) {
    val level = motion
    val shift = with(LocalDensity.current) { if (level.full) 12.dp.roundToPx() else 0 }
    val target = Panel(data, focus, annual)
    AnimatedContent(target, transitionSpec = {
        val delta = if (targetState.key.isEmpty()) -shift else shift
        (fadeIn(level.spec(Motion.focus), initialAlpha = .45f) +
            slideInVertically(level.spec(Motion.focus)) { delta }) togetherWith
            (fadeOut(level.spec(Motion.focus)) + slideOutVertically(level.spec(Motion.focus)) { -delta }) using null
    }, label = "分类明细") { panel ->
        val source = panel.data
        val income = source.income
        val kind = if (income) "收入" else "支出"
        val parent = panel.key
        val group = source.groups[parent]
        val bills = group?.bills.orEmpty()
        val s = rz
        val c = pal
        val tint = if (income) c.income else c.expense
        val input = if (panel == target) Modifier else Modifier.clearAndSetSemantics {}
            .pointerInput(Unit) { awaitEachGesture { awaitFirstDown(false, PointerEventPass.Initial).consume() } }
        CardBox(input) {
            Row(Modifier.fillMaxWidth().height(52.dp).padding(horizontal = Design.inset),
                verticalAlignment = Alignment.CenterVertically) {
                if (parent.isEmpty()) {
                    FitLabel("分类排行", 19, c.ink, Bold, Modifier.weight(1f))
                    Box(Modifier.width(88.dp).height(44.dp).hit(style = PressStyle.Key) {
                        trend(source.ranking.firstOrNull()?.name.orEmpty())
                    }, contentAlignment = Alignment.Center) { FitLabel("收支趋势", 15, c.tint, Medium) }
                    Space()
                    IconTap("List", if (panel.annual) "全年明细" else "本月明细",
                        ink = c.tint, size = 18, fill = c.soft, click = all)
                } else {
                    val title = bk.categoryName(kind, "", parent) + "明细"
                    val measure = rememberTextMeasurer()
                    val amount = money(group?.cents ?: 0L, bk.hidden)
                    BoxWithConstraints(Modifier.weight(1f)) {
                        val limit = with(LocalDensity.current) {
                            fun preferred(text: String, size: Int) =
                                measure.measure(text, TextStyle(fontWeight = Bold, fontSize = size.sp))
                                    .size.width.toDp().value
                            detailTitleWidth(maxWidth.value + 76, preferred(title, 19) + 1, preferred(amount, 17) + 2).dp
                        }
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            FitLabel(title, 19, c.ink, Bold, Modifier.width(limit))
                            Space(10)
                            Amount(group?.cents ?: 0L, 17, tint, Modifier.weight(1f).padding(end = 10.dp))
                        }
                    }
                    IconTap("Grid2X2", "全部分类", ink = c.tint, size = 18, fill = c.soft, click = reset)
                }
            }
            if (parent.isEmpty()) {
                if (source.ranking.isEmpty()) ReportEmpty("ChartPie",
                    (if (panel.annual) "该年" else "本月") + "还没有" + kind,
                    "可切换统计周期查看已有记录", "记一笔") { s.entry() }
                for (part in source.ranking) key(part.name) {
                    val name = bk.categoryName(kind, "", part.name)
                    val frac = max(0L, part.cents) / source.total
                    val percent = "%.1f%%".format(Locale.ROOT, frac * 100)
                    BoxWithConstraints(Modifier.padding(horizontal = Design.inset).fillMaxWidth().height(76.dp)
                        .hit("$name，${part.bills.size} 笔，$percent，查看收支趋势") { trend(part.name) }) {
                        val col = RankColumns(maxWidth.value)
                        Tile(part.name, 42, modifier = Modifier.offset(y = 17.dp))
                        Row(Modifier.offset(52.dp, 10.dp).width(maxWidth - 52.dp).height(26.dp),
                            verticalAlignment = Alignment.CenterVertically) {
                            FitLabel(name, 16, c.ink, Semi, Modifier.weight(1f))
                            Space(6)
                            Amount(part.cents, 16, tint, Modifier.width(col.price.dp), TextAlign.End)
                            Space(4)
                            Glyph("ChevronRight", 12, c.muted, Modifier.width(14.dp))
                        }
                        Box(Modifier.offset(52.dp, 47.dp).width(col.track.dp).height(4.dp).background(c.muted.copy(.11f), round(2))) {
                            if (frac > 0) Box(Modifier.fillMaxWidth(frac.toFloat()).fillMaxHeight().background(part.color, round(2)))
                        }
                        Box(Modifier.offset(col.percent.dp, 39.dp).width(51.dp).height(20.dp), contentAlignment = Alignment.CenterEnd) {
                            FitLabel(percent, 13, c.muted, Medium)
                        }
                    }
                }
            } else {
                Row(Modifier.padding(horizontal = Design.inset).fillMaxWidth().height(44.dp)
                    .clip(round(17)).background(c.soft).hit { trend(parent) }.padding(start = 15.dp, end = 16.dp),
                    verticalAlignment = Alignment.CenterVertically) {
                    Glyph("ChartColumn", 16, c.tint)
                    Space(11)
                    FitLabel("收支趋势", 15, c.tint, Semi, Modifier.weight(1f))
                    FitLabel("按月 · 按年", 14, c.muted, Medium)
                    Space(6)
                    Glyph("ChevronRight", 12, c.muted)
                }
                Gap(4)
                if (bills.isEmpty()) ReportEmpty("Grid2X2", (if (panel.annual) "该年" else "该月") + "此分类暂无记录",
                    "换一个分类，或切换统计周期", "查看全部分类", reset)
                bills.take(12).forEachIndexed { i, bill ->
                    Box { BillRow(bill); if (i > 0) Line(67) }
                }
                if (bills.size > 12) Box(Modifier.padding(horizontal = Design.inset).fillMaxWidth().height(48.dp)
                    .hit(style = PressStyle.Key, click = full), contentAlignment = Alignment.Center) {
                    FitLabel("全部 ${bills.size} 笔", 15, c.tint, Medium)
                }
            }
            Gap(8)
        }
    }
}
