package app.shizhang.pocketledger

import androidx.compose.animation.*
import androidx.compose.animation.core.*
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.shape.*
import androidx.compose.foundation.shape.GenericShape
import androidx.compose.foundation.text.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.*
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.input.*
import androidx.compose.ui.text.style.*
import androidx.compose.ui.unit.*
import java.time.*
import java.util.Locale
import kotlin.math.*
import kotlinx.coroutines.*

val filters = listOf("全部", "支出", "收入", "转账", "还款", "退款", "报销", "待报销")

fun Modifier.swipePeriod(key: Any, move: (Int) -> Unit) =
    pointerInput(key) {
        var travel = 0f
        detectHorizontalDragGestures(
            onDragStart = { travel = 0f },
            onDragEnd = { if (abs(travel) > 56.dp.toPx()) move(if (travel < 0) 1 else -1) },
        ) { change, dx ->
            change.consume()
            travel += dx
        }
    }

@Composable
fun HomeScreen(calendar: Boolean) {
    val s = rz
    val b = bk
    val date = s.day
    val ym = YearMonth.from(date)
    val period = if (calendar) ym.toString() else date.toString()
    val list = b.period(period)
    var filter by remember(s.active) { mutableStateOf("全部") }
    val filtered =
        remember(list, filter, b, calendar) {
            when {
                calendar || filter == "全部" -> list
                filter == "待报销" -> list.filter { b.pending(it) }
                else -> list.filter { it.type == filter }
            }
        }
    val sums = remember(list) { list.sumBills() }
    var selected by
        remember(period, filtered, s.chosenId) {
            mutableIntStateOf(filtered.indexOfFirst { it.id == s.chosenId }.coerceAtLeast(0))
        }
    val move: (Int) -> Unit = { step ->
        s.day = if (calendar) s.day.plusMonths(step.toLong()) else s.day.plusDays(step.toLong())
        s.chosenId = ""
    }
    val header =
        if (calendar) "${ym.year}年${ym.monthValue}月" else "${date.monthValue}月${date.dayOfMonth}日"
    BoxWithConstraints(Modifier.fillMaxSize().swipePeriod(period, move)) {
        val wheelBase = minOf(256.dp, maxOf(184.dp, minOf(maxWidth * .61f, maxHeight * .295f)))
        val nav = WindowInsets.navigationBars.asPaddingValues().calculateBottomPadding()
        val weeks = (ym.atDay(1).dayOfWeek.value % 7 + ym.lengthOfMonth() + 6) / 7
        val wheel =
            if (!calendar) wheelBase
            else minOf(wheelBase, (maxHeight - nav - 284.dp - 54.dp * weeks).coerceAtLeast(154.dp))
        Column(Modifier.fillMaxSize()) {
            Header(header, showWeek = !calendar)
            Box(Modifier.fillMaxWidth().height(wheel), contentAlignment = Alignment.Center) {
                if (filtered.isEmpty()) {
                    val active = filter != "全部" && !calendar
                    Column(
                        Modifier.fillMaxWidth(),
                        horizontalAlignment = Alignment.CenterHorizontally,
                    ) {
                        Glyph("ReceiptText", 36, pal.muted.copy(alpha = .72f))
                        Gap(10)
                        T(
                            when {
                                active -> "没有符合条件的账单"
                                calendar -> "本月还没有账单"
                                date == LocalDate.now() -> "今天还没有账单"
                                else -> "这一天没有账单"
                            },
                            17,
                            pal.ink,
                            Semi,
                        )
                        Gap(5)
                        T(
                            when {
                                active -> "清除筛选，查看当天全部明细"
                                b.rows.isEmpty() -> "先记一笔收支，或导入已有记录"
                                else -> "记账时可以选择交易日期"
                            },
                            14,
                            pal.muted,
                        )
                        Gap(5)
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            T(
                                if (active) "清除筛选" else "记一笔",
                                15,
                                pal.tint,
                                Semi,
                                Modifier.clip(round(15))
                                    .hit { if (active) filter = "全部" else s.entry() }
                                    .padding(horizontal = 22.dp, vertical = 13.dp),
                            )
                            if (!active && b.rows.isEmpty())
                                T(
                                    "从钱迹导入",
                                    15,
                                    pal.tint,
                                    Semi,
                                    Modifier.clip(round(15))
                                        .hit { s.open("exchange", "import") }
                                        .padding(13.dp),
                                )
                        }
                    }
                } else
                    Reel(filtered, selected, wheel) { index ->
                        selected = index
                        if (calendar) s.day = LocalDate.parse(filtered[index].day)
                    }
            }
            Row(
                Modifier.fillMaxWidth().height(47.dp).padding(start = 20.dp, end = 14.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                val prefix = if (calendar) "月" else if (date == LocalDate.now()) "今日" else ""
                val prior = if (calendar) b.period(ym.minusMonths(1).toString()) else emptyList()
                val last = remember(prior) { prior.sumBills() }
                for (i in 0..1) {
                    val amount = if (i == 0) sums.expense else sums.income
                    val delta = amount - if (i == 0) last.expense else last.income
                    Column(Modifier.weight(1f)) {
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            T(prefix + if (i == 0) "支出" else "收入", 14, pal.muted, Medium)
                            if (!b.hidden && prior.isNotEmpty() && list.isNotEmpty()) {
                                Space(5)
                                T(
                                    when {
                                        delta > 0 -> "▲"
                                        delta < 0 -> "▼"
                                        else -> "持平"
                                    } + if (delta == 0L) "" else compact(abs(delta)),
                                    11,
                                    if (i == 0) pal.expense else pal.income,
                                )
                            }
                        }
                        Amount(amount, 19, if (i == 0) pal.expense else pal.income)
                    }
                }
                IconTap(
                    if (b.hidden) "EyeOff" else "Eye",
                    if (b.hidden) "显示金额" else "隐藏金额",
                    ink = pal.muted,
                    size = 19,
                ) {
                    s.setHidden()
                }
            }
            Gap(5)
            Column(
                Modifier.fillMaxWidth()
                    .weight(1f)
                    .clip(RoundedCornerShape(topStart = 22.dp, topEnd = 22.dp))
                    .background(pal.paper)
            ) {
                if (calendar)
                    CalendarPanel(ym, list) { index ->
                        selected = index
                        s.chosenId = list.getOrNull(index)?.id.orEmpty()
                    }
                else Timeline(filtered, selected, filter) { filter = it }
            }
        }
    }
}

private val receiptShape = GenericShape { size, _ ->
    val w = size.width
    val h = size.height
    val teeth = (w / (h * .065f)).roundToInt().coerceIn(26, 56)
    val stride = w / teeth
    val edge = stride * .22f
    val split = h * .705f
    val r = stride * .7f
    moveTo(0f, edge)
    repeat(teeth) {
        lineTo((it + .5f) * stride, 0f)
        lineTo((it + 1) * stride, edge)
    }
    lineTo(w, split - r)
    cubicTo(w - 1.35f * r, split - r, w - 1.35f * r, split + r, w, split + r)
    lineTo(w, h - edge)
    repeat(teeth) {
        lineTo(w - (it + .5f) * stride, h)
        lineTo(w - (it + 1) * stride, h - edge)
    }
    lineTo(0f, split + r)
    cubicTo(1.35f * r, split + r, 1.35f * r, split - r, 0f, split - r)
    close()
}

@Composable
private fun Receipt(r: Bill, index: Int, count: Int, modifier: Modifier, click: () -> Unit) {
    val c = pal
    val b = bk
    val art = rz.art
    val grain = remember { art.load("art/grain.png")?.asImageBitmap() }
    BoxWithConstraints(
        modifier
            .shadow(
                7.dp,
                receiptShape,
                spotColor = Color.Black.copy(.25f),
                ambientColor = Color.Black.copy(.12f),
            )
            .clip(receiptShape)
            .background(c.receipt)
            .hit("账单详情", click = click)
    ) {
        val h = maxHeight
        if (grain != null)
            Image(
                grain,
                null,
                Modifier.fillMaxSize().alpha(if (c.dark) .13f else .22f),
                contentScale = ContentScale.FillBounds,
            )
        Canvas(Modifier.fillMaxSize()) {
            val y = size.height * .705f
            drawRect(c.tint.copy(.047f), Offset(0f, y), Size(size.width, size.height - y))
            drawLine(
                c.muted.copy(.46f),
                Offset(13.dp.toPx(), y),
                Offset(size.width - 13.dp.toPx(), y),
                .9.dp.toPx(),
                pathEffect = PathEffect.dashPathEffect(floatArrayOf(4.dp.toPx(), 3.dp.toPx())),
            )
        }
        Row(
            Modifier.fillMaxWidth().height(h * .29f).padding(horizontal = 19.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Glyph("Sunrise", 17, c.tint)
            Space(5)
            T("日账", 14, c.tint, Bold)
            Space(9)
            Box(Modifier.size(1.dp, 12.dp).background(c.line))
            Space(9)
            T(r.type + "凭证", 12, c.muted, Medium, Modifier.weight(1f))
            Canvas(Modifier.size(54.dp, 16.dp)) {
                var x = 0f
                for (v in listOf(2, 1, 1, 3, 1, 2, 1, 1, 2, 3, 1, 2, 1, 1, 3, 1, 2, 1)) {
                    drawRect(c.muted.copy(.63f), Offset(x, 0f), Size(v.dp.toPx(), size.height))
                    x += (v + 1.4f).dp.toPx()
                }
            }
            Space(8)
            T(String.format(Locale.ROOT, "%02d / %02d", index + 1, count), 12, c.muted, Medium)
        }
        Row(
            Modifier.fillMaxWidth()
                .offset(y = h * .275f)
                .height(h * .43f)
                .padding(horizontal = 20.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Tile(r.label, 36, r.category)
            Space(10)
            T(b.label(r), 18, c.ink, Bold, Modifier.weight(.42f))
            Space(5)
            Amount(
                r.amount,
                36,
                c.bill(r),
                Modifier.weight(.58f),
                TextAlign.End,
                prefix = if (r.move) "" else if (r.credit) "+" else "−",
            )
        }
        Row(
            Modifier.fillMaxWidth()
                .align(Alignment.BottomCenter)
                .height(h * .295f)
                .padding(horizontal = 20.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Tile(r.from, 18)
            Space(7)
            T(r.accountText(b), 14, c.muted, Medium, Modifier.weight(1f))
            T(r.date.substring(5, 16), 13, c.muted)
        }
    }
}

@Composable
private fun Reel(rows: List<Bill>, selection: Int, height: Dp, select: (Int) -> Unit) {
    val s = rz
    val step = with(LocalDensity.current) { height.toPx() * .407f }
    var pos by remember(rows) { mutableFloatStateOf(selection.toFloat()) }
    var dragging by remember { mutableStateOf(false) }
    val last = rows.lastIndex.toFloat()
    var animation by remember { mutableStateOf<Job?>(null) }
    val scope = rememberCoroutineScope()
    fun place(next: Float) {
        pos = next
        val index = next.roundToInt().coerceIn(0, rows.lastIndex)
        if (selection != index) select(index)
    }
    fun settle(target: Float) {
        animation?.cancel()
        animation =
            scope.launch {
                animate(pos, target, animationSpec = spring(.84f, 220f)) { v, _ -> place(v) }
                dragging = false
            }
    }
    LaunchedEffect(selection) {
        if (!dragging && abs(pos - selection) > .01f) settle(selection.toFloat())
    }
    Box(
        Modifier.fillMaxSize()
            .clipToBounds()
            .draggable(
                rememberDraggableState { dy ->
                    val next = pos - dy / step
                    val bounded = next.coerceIn(0f, last)
                    place(bounded + (next - bounded).coerceIn(-.4f, .4f) * .35f)
                },
                Orientation.Vertical,
                onDragStarted = {
                    animation?.cancel()
                    dragging = true
                },
                onDragStopped = { velocity ->
                    val target =
                        (pos - (velocity / step * .135f).coerceIn(-12f, 12f))
                            .roundToInt()
                            .toFloat()
                            .coerceIn(0f, last)
                    settle(target)
                },
            ),
        contentAlignment = Alignment.Center,
    ) {
        val center = pos.roundToInt().coerceIn(0, rows.lastIndex)
        for (i in maxOf(0, center - 3)..minOf(rows.lastIndex, center + 3)) key(rows[i].id) {
            val dy = i - pos
            val fall = abs(dy)
            Receipt(
                rows[i],
                i,
                rows.size,
                Modifier.padding(horizontal = 17.dp)
                    .fillMaxWidth()
                    .height(height * .649f)
                    .zIndex(4f - fall)
                    .graphicsLayer {
                        translationY = dy * step
                        rotationX = -dy.coerceIn(-1.4f, 1.4f) * 24f
                        scaleX = 1f - minOf(.18f, fall * .088f)
                        scaleY = 1f - minOf(.34f, fall * .17f)
                        alpha = (1f - .48f * fall).coerceIn(0f, 1f)
                        cameraDistance = 12 * density
                    },
            ) {
                if (center == i) s.open("detail", rows[i].id)
                else {
                    dragging = true
                    settle(i.toFloat())
                }
            }
        }
    }
}

@Composable
fun BillRow(r: Bill, selected: Boolean = false, timeline: Boolean = false) {
    val s = rz
    val b = bk
    val c = pal
    Row(
        Modifier.padding(horizontal = 10.dp, vertical = 3.dp)
            .fillMaxWidth()
            .height(64.dp)
            .clip(round(14))
            .background(if (selected) c.soft else Color.Transparent)
            .hit {
                s.chosenId = r.id
                s.open("detail", r.id)
            }
            .padding(horizontal = 10.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Box(
            Modifier.width(3.dp)
                .height(16.dp)
                .background(if (selected) c.tint else Color.Transparent, CircleShape)
        )
        if (timeline) {
            Space(6)
            T(r.time, 13, c.muted, modifier = Modifier.width(46.dp))
        }
        Tile(r.label, 39, r.category)
        Space(12)
        Column(Modifier.weight(1f)) {
            T(b.label(r), 16, c.ink, Semi)
            Gap(2)
            T(
                if (timeline) r.accountText(b) else r.day.substring(5) + "  " + r.accountText(b),
                13,
                c.muted,
            )
        }
        Space(6)
        val sign = if (b.hidden || r.move) "" else if (r.credit) "+" else "−"
        Column(horizontalAlignment = Alignment.End, modifier = Modifier.widthIn(max = 127.dp)) {
            T(sign + money(r.amount, b.hidden, false), 17, c.bill(r), Bold)
            if (!b.hidden && r.currency != BASE)
                T(r.currency + " " + decimal(r.original), 11, c.muted)
        }
    }
}

@Composable
private fun Timeline(list: List<Bill>, selected: Int, filter: String, set: (String) -> Unit) {
    val s = rz
    val scroll = rememberLazyListState()
    LaunchedEffect(selected, list) {
        if (list.isNotEmpty()) {
            val range = scroll.layoutInfo.visibleItemsInfo
            if (
                selected < scroll.firstVisibleItemIndex ||
                    selected >= (range.lastOrNull()?.index ?: 0)
            )
                scroll.animateScrollToItem(selected)
        }
    }
    Row(
        Modifier.fillMaxWidth().height(52.dp).padding(start = 20.dp, end = 14.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        T("明细", 19, pal.ink, Bold)
        Space(11)
        T(
            (if (filter == "全部") "" else "$filter · ") + "${list.size} 笔",
            14,
            if (filter == "全部") pal.muted else pal.tint,
            modifier = Modifier.weight(1f),
        )
        IconTap("List", "全部账单", size = 22) { s.open("list", item = ListFilter("全部账单")) }
        Space(9)
        IconTap("ListFilter", "筛选明细", ink = if (filter == "全部") pal.ink else pal.tint) {
            s.choose(Choice("筛选明细", filters, filter, pick = set))
        }
    }
    LazyColumn(
        Modifier.fillMaxSize(),
        state = scroll,
        contentPadding =
            PaddingValues(
                bottom =
                    92.dp + WindowInsets.navigationBars.asPaddingValues().calculateBottomPadding()
            ),
    ) {
        itemsIndexed(list, key = { _, r -> r.id }) { i, row ->
            if (i > 0 && i != selected && i - 1 != selected) Line(128)
            BillRow(row, i == selected, true)
        }
    }
}

@Composable
private fun CalendarPanel(ym: YearMonth, rows: List<Bill>, select: (Int) -> Unit) {
    val s = rz
    val b = bk
    var mode by remember { mutableStateOf(b.raw.optInt("androidCalendarMode")) }
    var icons by remember { mutableStateOf(b.raw.flag("androidCalendarIcons")) }
    Row(
        Modifier.fillMaxWidth().padding(horizontal = 14.dp).height(52.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        T(
            "本月明细",
            16,
            pal.ink,
            Semi,
            Modifier.hit { s.open("list", item = ListFilter("本月明细", rows.map { it.id }.toSet())) }
                .padding(horizontal = 6.dp, vertical = 11.dp),
        )
        T("${rows.size} 笔", 12, pal.muted, modifier = Modifier.weight(1f))
        IconTap("ChevronLeft", "上个月", size = 18) { s.day = s.day.minusMonths(1) }
        val modes = listOf("收支", "支出", "收入")
        T(
            modes[mode.coerceIn(0, 2)],
            14,
            pal.tint,
            Semi,
            Modifier.hit {
                    s.choose(
                        Choice("月历金额", modes, modes.getOrNull(mode).orEmpty()) {
                            mode = modes.indexOf(it)
                            s.patch("androidCalendarMode" to mode)
                        }
                    )
                }
                .padding(6.dp),
        )
        IconTap("LayoutGrid", "切换分类图标", ink = if (icons) pal.tint else pal.muted, size = 17) {
            icons = !icons
            s.patch("androidCalendarIcons" to icons)
        }
        IconTap("ChevronRight", "下个月", size = 18) { s.day = s.day.plusMonths(1) }
    }
    Row(Modifier.padding(horizontal = 10.dp)) {
        for (c in "日一二三四五六") T(
            c.toString(),
            12,
            pal.muted,
            Semi,
            Modifier.weight(1f),
            TextAlign.Center,
        )
    }
    val start = ym.atDay(1).dayOfWeek.value % 7
    val weeks = (start + ym.lengthOfMonth() + 6) / 7
    BoxWithConstraints(Modifier.fillMaxWidth().fillMaxHeight().padding(horizontal = 9.dp)) {
        val rowH =
            ((maxHeight -
                    WindowInsets.navigationBars.asPaddingValues().calculateBottomPadding() -
                    83.dp) / weeks)
                .coerceIn(54.dp, 89.dp)
        Column(
            Modifier.verticalScroll(rememberScrollState())
                .padding(
                    bottom =
                        WindowInsets.navigationBars.asPaddingValues().calculateBottomPadding() +
                            92.dp,
                    top = 6.dp,
                )
        ) {
            repeat(weeks) { week ->
                Row {
                    repeat(7) cell@{ col ->
                        val day = week * 7 + col + 1 - start
                        if (day !in 1..ym.lengthOfMonth()) {
                            Spacer(Modifier.weight(1f))
                            return@cell
                        }
                        val date = ym.atDay(day)
                        val selected = date == s.day
                        val bills = b.days[date.toString()].orEmpty()
                        val totals = bills.sumBills()
                        val today = date == LocalDate.now()
                        Column(
                            Modifier.weight(1f)
                                .height(rowH)
                                .clip(round(13))
                                .background(if (selected) pal.soft else Color.Transparent)
                                .hit(date.toString()) {
                                    if (s.day == date && bills.isNotEmpty())
                                        s.open(
                                            "list",
                                            item =
                                                ListFilter(
                                                    dayLabel(date.toString()),
                                                    bills.map { it.id }.toSet(),
                                                ),
                                        )
                                    else {
                                        s.day = date
                                        val ix = rows.indexOfFirst { it.day == date.toString() }
                                        if (ix >= 0) select(ix)
                                    }
                                }
                                .padding(top = 4.dp),
                            horizontalAlignment = Alignment.CenterHorizontally,
                        ) {
                            T(
                                day.toString(),
                                15,
                                if (selected || today) pal.tint else pal.ink,
                                if (selected || today) Bold else Medium,
                            )
                            Box(
                                Modifier.size(4.dp)
                                    .background(
                                        if (today) pal.tint else Color.Transparent,
                                        CircleShape,
                                    )
                            )
                            if (icons && bills.isNotEmpty()) {
                                Row {
                                    bills
                                        .distinctBy { it.category }
                                        .take(2)
                                        .forEach { Tile(it.label, 17, it.category) }
                                }
                            } else {
                                if (mode != 2 && totals.expense != 0L)
                                    T(compact(totals.expense, b.hidden), 10, pal.expense, Semi)
                                if (mode != 1 && totals.income != 0L)
                                    T(compact(totals.income, b.hidden), 10, pal.income, Semi)
                            }
                        }
                    }
                }
            }
        }
    }
}
