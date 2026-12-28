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
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.*
import androidx.compose.ui.input.pointer.*
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.*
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

class TicketSelection {
    var filter by mutableStateOf("全部")
    var dayId by mutableStateOf("")
    var monthId by mutableStateOf("")

    fun index(rows: List<Bill>, calendar: Boolean): Int {
        val id = if (calendar) monthId else dayId
        return if (id.isBlank()) 0 else rows.indexOfFirst { it.id == id }.coerceAtLeast(0)
    }
}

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
fun HomeScreen(calendar: Boolean, date: LocalDate, settled: Boolean = false) {
    val s = rz
    val b = bk
    val flight = LocalFlight.current
    val ym = YearMonth.from(date)
    val period = if (calendar) ym.toString() else date.toString()
    val list = b.period(period)
    val tickets = s.tickets
    val filter = if (calendar) "全部" else tickets.filter
    val filtered =
        remember(list, filter, b, calendar) {
            when {
                calendar || filter == "全部" -> list
                filter == "待报销" -> list.filter { b.pending(it) }
                else -> list.filter { it.type == filter }
            }
        }
    val sums = remember(list) { list.sumBills() }
    val selected =
        remember(filtered, tickets.dayId, tickets.monthId) { tickets.index(filtered, calendar) }
    val header =
        if (calendar) "${ym.year}年${ym.monthValue}月" else "${date.monthValue}月${date.dayOfMonth}日"
    BoxWithConstraints(Modifier.fillMaxSize()) {
        val wheelBase = minOf(256.dp, maxOf(184.dp, minOf(maxWidth * .61f, maxHeight * .295f)))
        val nav = WindowInsets.navigationBars.asPaddingValues().calculateBottomPadding()
        val wheel = minOf(wheelBase, (maxHeight - nav - 345.dp).coerceAtLeast(118.dp))
        Column(Modifier.fillMaxSize()) {
            Column(
                Modifier.graphicsLayer {
                    // Only the lower lists travel between the tabs.
                    if (flight != null) alpha = if (calendar == (s.tab == 1)) 1f else 0f
                }
            ) {
                Header(header, showWeek = !calendar, shownDay = if (date != s.day) date else null)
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
                                        .hit { if (active) tickets.filter = "全部" else s.entry() }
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
                        key(period, filter, b) {
                            val activePage =
                                settled && flight?.active == false && calendar == (s.tab == 1)
                            Reel(filtered, selected, wheel, activePage) { index ->
                                val row = filtered[index]
                                if (calendar) {
                                    tickets.monthId = row.id
                                    s.day = LocalDate.parse(row.day)
                                } else tickets.dayId = row.id
                            }
                        }
                }
                Row(
                    Modifier.fillMaxWidth().height(47.dp).padding(start = 20.dp, end = 14.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    val prefix = if (calendar) "月" else if (date == LocalDate.now()) "今日" else ""
                    val prior =
                        if (calendar) b.period(ym.minusMonths(1).toString()) else emptyList()
                    val last = remember(prior) { prior.sumBills() }
                    for (i in 0..1) {
                        val amount = if (i == 0) sums.expense else sums.income
                        val delta = amount - if (i == 0) last.expense else last.income
                        Column(Modifier.weight(1f).padding(end = 8.dp)) {
                            Row(
                                Modifier.height(20.dp),
                                verticalAlignment = Alignment.CenterVertically,
                            ) {
                                FitLabel(
                                    prefix + if (i == 0) "支出" else "收入",
                                    14,
                                    pal.muted,
                                    Medium,
                                    Modifier.weight(1f, fill = false),
                                )
                                if (!b.hidden && prior.isNotEmpty() && list.isNotEmpty()) {
                                    Space(5)
                                    AmountText(
                                        when {
                                            delta > 0 -> "▲"
                                            delta < 0 -> "▼"
                                            else -> "持平"
                                        } + if (delta == 0L) "" else compact(abs(delta)),
                                        11,
                                        if (i == 0) pal.expense else pal.income,
                                        modifier = Modifier.weight(1f, fill = false),
                                    )
                                }
                            }
                            Box(Modifier.height(27.dp), contentAlignment = Alignment.CenterStart) {
                                Amount(amount, 19, if (i == 0) pal.expense else pal.income)
                            }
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
            }
            Gap(1)
            Box(
                Modifier.fillMaxWidth()
                    .weight(1f)
                    .clip(RoundedCornerShape(topStart = 22.dp, topEnd = 22.dp))
                    .background(
                        if (flight?.active == true && !calendar) Color.Transparent else pal.paper
                    )
            ) {
                Column(
                    Modifier.fillMaxWidth()
                        .fillMaxHeight()
                        .padding(bottom = nav + 80.dp)
                        .flightPanel(calendar)
                        .background(pal.paper)
                ) {
                    if (calendar) CalendarPanel(ym, list, date)
                    else Timeline(filtered, selected, filter) { tickets.filter = it }
                }
            }
        }
    }
}

// A graphics layer can be measured at 0 x 0 while the window is being resized.
internal fun receiptTeeth(width: Float, height: Float): Int {
    if (width <= 0f || height <= 0f || !width.isFinite() || !height.isFinite()) return 0
    return (width / (height * .065f)).roundToInt().coerceIn(26, 56)
}

private val receiptShape = GenericShape { size, _ ->
    val w = size.width
    val h = size.height
    val teeth = receiptTeeth(w, h)
    if (teeth == 0) return@GenericShape
    val stride = w / teeth
    val edge = stride * .22f
    val split = h * .705f
    val r = stride * .7f
    val corner = h * .034f
    moveTo(corner, 0f)
    lineTo(w - corner, 0f)
    quadraticTo(w, 0f, w, corner)
    lineTo(w, split - r)
    cubicTo(w - 1.35f * r, split - r, w - 1.35f * r, split + r, w, split + r)
    lineTo(w, h - edge)
    repeat(teeth) {
        lineTo(w - (it + .5f) * stride, h)
        lineTo(w - (it + 1) * stride, h - edge)
    }
    lineTo(0f, split + r)
    cubicTo(1.35f * r, split + r, 1.35f * r, split - r, 0f, split - r)
    lineTo(0f, corner)
    quadraticTo(0f, 0f, corner, 0f)
    close()
}

@Composable
private fun Receipt(
    r: Bill,
    index: Int,
    count: Int,
    modifier: Modifier,
    distance: () -> Float,
    click: (RecordAnchors) -> Unit,
) {
    val c = pal
    val b = bk
    val art = rz.art
    val grain = remember { art.load("art/grain.png")?.asImageBitmap() }
    val anchors = remember(r.id) { RecordAnchors() }
    BoxWithConstraints(modifier.hit("账单详情", vibrate = false) { click(anchors) }) {
        val h = maxHeight
        val paperWidth = maxWidth
        Box(
            Modifier.fillMaxSize()
                .graphicsLayer {
                    val f = smooth(distance())
                    alpha = fraction(1 - 1.6f * f)
                    scaleX = 1 - .42f * f
                    scaleY = scaleX
                }
                .shadow(
                    10.dp,
                    receiptShape,
                    spotColor = Color.Black.copy(if (c.dark) .22f else .11f),
                )
                .clip(receiptShape)
                .background(c.receipt)
        ) {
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
                FitLabel("日账", 14, c.tint, Bold, Modifier.widthIn(max = 34.dp))
                Space(9)
                Box(Modifier.size(1.dp, 12.dp).background(c.line))
                Space(9)
                FitLabel(
                    r.type + "凭证",
                    12,
                    c.muted,
                    Medium,
                    Modifier.weight(1f).padding(end = 4.dp),
                )
                Canvas(Modifier.size(54.dp, 16.dp)) {
                    var x = 0f
                    for (v in listOf(2, 1, 1, 3, 1, 2, 1, 1, 2, 3, 1, 2, 1, 1, 3, 1, 2, 1)) {
                        drawRect(c.muted.copy(.63f), Offset(x, 0f), Size(v.dp.toPx(), size.height))
                        x += (v + 1.4f).dp.toPx()
                    }
                }
                Space(8)
                FitLabel(
                    String.format(Locale.ROOT, "%02d / %02d", index + 1, count),
                    12,
                    c.muted,
                    Medium,
                    Modifier.widthIn(max = 58.dp),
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
                if (r.accountText(b).length <= 7)
                    FitLabel(
                        r.accountText(b),
                        14,
                        c.muted,
                        Medium,
                        Modifier.weight(1f).padding(end = 6.dp),
                    )
                else
                    T(
                        r.accountText(b),
                        14,
                        c.muted,
                        Medium,
                        Modifier.weight(1f).padding(end = 6.dp),
                    )
                FitLabel(
                    r.date.substring(5, 16),
                    13,
                    c.muted,
                    Medium,
                    Modifier.widthIn(max = 110.dp),
                )
            }
        }
        Row(
            Modifier.fillMaxWidth()
                .offset(y = h * .275f)
                .height(h * .43f)
                .padding(horizontal = 20.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Tile(
                r.label,
                36,
                r.category,
                Modifier.recordPart(anchors, 0, r).graphicsLayer {
                    val f = smooth(distance())
                    scaleX = 1 - .31f * f
                    scaleY = scaleX
                    translationX = f * 19.dp.toPx()
                },
            )
            Space(10)
            // Measure the price first, leaving a small caption gutter instead of a fixed
            // percentage.
            val label = b.label(r)
            val captionModifier =
                Modifier.weight(1f)
                    .wrapContentWidth(Alignment.Start)
                    .recordPart(anchors, 1, r)
                    .graphicsLayer {
                        val f = smooth(distance())
                        scaleX = 1 - .25f * f
                        scaleY = scaleX
                        translationX = f * 12.dp.toPx()
                    }
            if (label.length <= 4) FitLabel(label, 19, c.ink, Bold, captionModifier)
            else T(label, 19, c.ink, Bold, captionModifier)
            Space(8)
            Amount(
                r.amount,
                ((paperWidth.value + 34) * .10f).roundToInt().coerceIn(24, 42),
                c.bill(r),
                Modifier.widthIn(max = (paperWidth - 136.dp).coerceAtLeast(1.dp))
                    .recordPart(anchors, 2, r)
                    .graphicsLayer {
                        val f = smooth(distance())
                        scaleX = 1 - .54f * f
                        scaleY = scaleX
                        translationX =
                            -f *
                                min(
                                    paperWidth.toPx() * .135f,
                                    max(
                                        0f,
                                        .27f * size.width +
                                            .125f *
                                                (paperWidth.toPx() - 94.dp.toPx() - size.width) -
                                            12.dp.toPx(),
                                    ),
                                )
                    },
                TextAlign.End,
                prefix = if (r.move) "" else if (r.credit) "+" else "−",
                weight = Heavy,
            )
        }
    }
}

@Composable
private fun Reel(
    rows: List<Bill>,
    selection: Int,
    height: Dp,
    activePage: Boolean,
    select: (Int) -> Unit,
) {
    val s = rz
    val step = height.value * .407f
    val view = LocalView.current
    val level = motion
    val scope = rememberCoroutineScope()
    var pos by remember { mutableFloatStateOf(selection.toFloat()) }
    var glide by remember { mutableStateOf<Job?>(null) }
    var moving by remember { mutableStateOf(false) }
    val last = rows.lastIndex
    val hint = rememberSwipeHint(SwipeHint.Receipt, rows.size, activePage && !moving)
    val center by remember { derivedStateOf { pos.roundToInt().coerceIn(0, last) } }
    val choose by rememberUpdatedState(select)
    val currentPage by rememberUpdatedState(activePage)
    fun settle(index: Int, speed: Float = 0f, origin: Int? = null) {
        glide?.cancel()
        moving = true
        val start = pos
        glide =
            scope.launch {
                val animation = ReelGlide(start * step, index * step, speed, step)
                var cue = origin != null && origin != index
                val ms = if (level.full && animation.distance > .25f) (animation.time * 1000).toInt() else 0
                frames(ms) { t ->
                    pos = mix(start, index.toFloat(), glideAt(t, animation.slope))
                    if (cue && animation.landed(t, index - pos)) {
                        cue = false
                        if (currentPage && s.foreground && s.stack.isEmpty()) view.pulse()
                    }
                }
                pos = index.toFloat()
                moving = false
                choose(index)
            }
    }
    LaunchedEffect(selection) { if (!moving && center != selection) settle(selection) }
    Box(
        Modifier.fillMaxSize().clipToBounds().pointerInput(rows, step, level) {
            awaitEachGesture {
                val down = awaitFirstDown(false)
                hint.dismiss()
                val caught = glide?.isActive == true
                val origin = center
                glide?.cancel()
                val drag = ReelDrag(step, rows.size, pos * step, level.full)
                var lastY = down.position.y
                var active = false
                var cancelled = false
                var up = down.uptimeMillis
                while (true) {
                    val e = awaitPointerEvent()
                    val p = e.changes.first()
                    up = p.uptimeMillis
                    if (e.changes.size != 1) {
                        cancelled = true
                        break
                    }
                    if (!p.pressed) {
                        if (caught) p.consume()
                        break
                    }
                    val d = p.position - down.position
                    if (!active) {
                        if (abs(d.x) > abs(d.y) * 1.12f && abs(d.x) > 3.dp.toPx()) {
                            cancelled = true
                            break
                        }
                        if (abs(d.y) < 3.dp.toPx()) continue
                        if (p.isConsumed) {
                            cancelled = true
                            break
                        }
                        moving = true
                        active = true
                    }
                    p.consume()
                    pos = drag.move((lastY - p.position.y) / density, up) / step
                    lastY = p.position.y
                }
                if (active || caught) {
                    val speed = if (cancelled) 0f else drag.release(up)
                    settle(drag.target(speed), speed, if (cancelled) null else origin)
                }
            }
        },
        contentAlignment = Alignment.Center,
    ) {
        val first = (center - 3).coerceIn(0, max(0, rows.size - 7))
        for (i in first..min(last, first + 6)) key(rows[i].id) {
            Receipt(
                rows[i],
                i,
                rows.size,
                Modifier.padding(horizontal = 17.dp)
                    .fillMaxWidth()
                    .height(height * .649f)
                    .zIndex(if (i == center) 2f else 1f)
                    .graphicsLayer {
                        val distance = abs(pos.coerceIn(0f, last.toFloat()) - i)
                        val nudge = hint.nudge * (if (selection == last) 7 else -7).dp.toPx()
                        translationY = (i - pos) * step.dp.toPx() + nudge
                        alpha = (1 - smooth(distance) * .37f) * fraction((1.27f - distance) / .27f)
                        if (i < selection && selection != last) alpha *= 1 - hint.alpha
                    }
                    .then(if (abs(center - i) > 1) Modifier.clearAndSetSemantics {} else Modifier),
                { abs(pos.coerceIn(0f, last.toFloat()) - i) },
            ) { anchor ->
                if (center == i && !moving) {
                    view.pulse()
                    s.openRecord(rows[i], anchor)
                } else settle(i, origin = center)
            }
        }
        SwipeHintLabel(
            hint,
            Modifier.align(if (selection == last) Alignment.BottomCenter else Alignment.TopCenter)
                .zIndex(3f)
                .heightIn(max = height * .14f),
        )
    }
}

@Composable
fun BillRow(r: Bill, selected: Boolean = false, timeline: Boolean = false) {
    val s = rz
    val b = bk
    val c = pal
    val anchors = remember(r.id) { RecordAnchors() }
    Row(
        Modifier.padding(horizontal = 10.dp, vertical = 3.dp)
            .fillMaxWidth()
            .height(64.dp)
            .clip(round(14))
            .background(if (selected) c.soft else Color.Transparent)
            .hit {
                if (timeline) s.tickets.dayId = r.id
                s.openRecord(r, anchors)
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
            FitLabel(r.time, 13, c.muted, modifier = Modifier.width(46.dp).padding(end = 4.dp))
        }
        Box {
            if (timeline)
                Box(
                    Modifier.align(Alignment.BottomCenter)
                        .offset(y = 22.dp)
                        .width(1.dp)
                        .height(22.dp)
                        .background(c.muted.copy(.16f))
                )
            Tile(
                r.label,
                39,
                r.category,
                Modifier.recordPart(anchors, 0, r).flightIcon(r, timeline),
            )
        }
        Space(12)
        BoxWithConstraints(Modifier.weight(1f)) {
            val limit = (maxWidth - 48.dp).coerceAtLeast(1.dp)
            Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                Column(Modifier.weight(1f)) {
                    val label = b.label(r)
                    if (!timeline && label.length <= 4 && r.note.isNotBlank())
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            FitLabel(label, 16, c.ink, Semi, Modifier.recordPart(anchors, 1, r))
                            Space(6)
                            T(r.note, 13, c.muted, modifier = Modifier.weight(1f))
                        }
                    else if (label.length <= 4)
                        FitLabel(label, 16, c.ink, Semi, Modifier.recordPart(anchors, 1, r))
                    else
                        T(
                            label,
                            16,
                            c.ink,
                            Semi,
                            Modifier.heightIn(max = 32.dp).recordPart(anchors, 1, r),
                        )
                    Gap(2)
                    val detail =
                        if (timeline) r.accountText(b)
                        else {
                            val refund = if (r.type == "支出") b.refunded(r.id) else 0L
                            val caption =
                                when {
                                    refund > 0 && !b.pending(r) ->
                                        if (refund == r.amount) "已全退" else "部分退款"
                                    r.coupon != 0L && !b.pending(r) -> "含优惠"
                                    else -> r.accountText(b)
                                }
                            (if (r.day == today()) r.time else r.date.substring(5, 16)) +
                                " · " +
                                caption
                        }
                    if (detail.length <= 5) FitLabel(detail, 13, c.muted)
                    else T(detail, 13, c.muted, modifier = Modifier.heightIn(max = 28.dp))
                }
                Space(8)
                val sign = if (b.hidden || r.move) "" else if (r.credit) "+" else "−"
                Column(
                    horizontalAlignment = Alignment.End,
                    modifier = Modifier.widthIn(max = limit),
                ) {
                    AmountText(
                        sign + money(r.amount, b.hidden, false),
                        17,
                        c.bill(r),
                        modifier = Modifier.heightIn(max = 39.dp).recordPart(anchors, 2, r),
                    )
                    if (!b.hidden && r.currency != BASE)
                        AmountText(r.currency + " " + decimal(r.original), 11, c.muted, Medium)
                }
            }
        }
    }
}

@Composable
private fun Timeline(list: List<Bill>, selected: Int, filter: String, set: (String) -> Unit) {
    val s = rz
    val scroll = rememberLazyListState()
    val level = motion
    var revealed by rememberSaveable { mutableStateOf("") }
    val target = list.getOrNull(selected)?.id.orEmpty()
    LaunchedEffect(target) {
        if (target.isNotEmpty() && target != revealed) {
            revealed = target
            val range = scroll.layoutInfo.visibleItemsInfo
            if (
                selected < scroll.firstVisibleItemIndex ||
                    selected >= (range.lastOrNull()?.index ?: 0)
            )
                if (level.full) scroll.animateScrollToItem(selected)
                else scroll.scrollToItem(selected)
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
        contentPadding = PaddingValues(bottom = 12.dp),
    ) {
        itemsIndexed(list, key = { _, r -> r.id }) { i, row ->
            if (i > 0 && i != selected && i - 1 != selected) Line(128)
            BillRow(row, i == selected, true)
        }
    }
}
