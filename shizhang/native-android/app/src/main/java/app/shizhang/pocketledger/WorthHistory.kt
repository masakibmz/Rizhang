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

import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.rememberTextMeasurer

@Composable
fun WorthHistory(account: String) {
    val b = bk
    val s = rz
    val c = pal
    val page = LocalRoute.current
    val single = account.isNotEmpty()
    val blocked = single && account in b.hiddenCards
    val active = s.foreground && LocalWindowInfo.current.isWindowFocused &&
        s.navigation.top === page && !page.closing && !page.tracking
    // Never retain the reveal flag in the navigation stack or in saved instance state.
    var privacy by remember(page, b, active) { mutableStateOf(WorthPrivacy(b.hidden, blocked)) }
    val view = LocalView.current
    Column(Modifier.fillMaxSize().background(c.canvas)) {
        Box {
            SheetHeader(if (single) "账户余额趋势" else "净资产趋势")
            if (b.hidden && !blocked) Box(Modifier.align(Alignment.CenterEnd).padding(end = 10.dp, top = 6.dp)
                .size(44.dp).semantics { contentDescription = "按住临时显示本页金额" }
                .pointerInput(page, b, active) {
                    if (!active) return@pointerInput
                    awaitEachGesture {
                        val down = awaitFirstDown()
                        down.consume()
                        try {
                            privacy = privacy.press(active)
                            view.pulse()
                            while (true) {
                                val e = awaitPointerEvent().changes.singleOrNull() ?: break
                                if (e.id != down.id || !e.pressed || e.isConsumed ||
                                    e.position.x !in 0f..size.width.toFloat() ||
                                    e.position.y !in 0f..size.height.toFloat()) break
                                e.consume()
                            }
                        } finally { privacy = privacy.release() }
                    }
                }, contentAlignment = Alignment.Center) {
                Glyph(if (privacy.masked) "EyeOff" else "Eye", 17, c.tint)
            }
        }
        Column(Modifier.fillMaxWidth().weight(1f).verticalScroll(rememberScrollState())
            .padding(horizontal = Design.inset, vertical = 12.dp)) {
            if (privacy.masked) {
                CardBox {
                    ReportEmpty("EyeOff", "金额已隐藏", if (blocked) "请先在钱包显示这张卡片。"
                        else "按住右上角的眼睛，临时查看本页金额。", "返回") { s.pop() }
                }
            } else key(account, b, today()) {
                val end = LocalDate.now()
                val series by produceState<WorthSeries?>(null) {
                    value = withContext(Dispatchers.Default) { b.worthHistory(account, end) }
                }
                val history = series
                when {
                    history == null -> Box(Modifier.fillMaxWidth().height(148.dp), contentAlignment = Alignment.Center) {
                        BusyMark(Modifier.size(26.dp))
                    }
                    history.points.isEmpty() -> CardBox {
                        ReportEmpty("ChartSpline", "暂无可用余额", if (single) "在账户详情中校准余额后即可查看。"
                            else "请填写余额，并确认有账户计入净资产。", "返回") { s.pop() }
                    }
                    else -> WorthContent(history, account)
                }
            }
        }
    }
}

private fun Int.dateText() = LocalDate.ofEpochDay(toLong()).toString()

@Composable
private fun WorthContent(series: WorthSeries, account: String) {
    val b = bk
    val c = pal
    val s = rz
    val single = account.isNotEmpty()
    var selection by rememberPage("range") { mutableIntStateOf(1) }
    val ranges = remember(series) { listOf(30, 90, 365, 0).map { WorthRange(series, it) } }
    val range = ranges[selection]
    var day by remember(series) { mutableIntStateOf(range.last) }
    val current = series.points[series.index(day)]
    val chart = range.first != range.last
    if (chart) {
        Segments(listOf("近30天", "近90天", "近365天", "全部"), selection, Modifier.fillMaxWidth()) {
            selection = it
            if (day < ranges[it].first) day = range.last
        }
        Gap()
    }
    CardBox {
        Column(Modifier.padding(horizontal = 16.dp)) {
            Gap()
            val name = if (single) b.accountName(account) else if (chart) "计入 ${current.coverage} 个账户" else "净资产"
            Box(Modifier.height(24.dp), contentAlignment = Alignment.CenterStart) {
                FitLabel("${day.dateText()}  ·  $name", 14, c.muted, Medium)
            }
            Box(Modifier.height(48.dp).fillMaxWidth().semantics {
                customActions = listOf(
                    CustomAccessibilityAction("前一天") { if (day > range.first) { day--; true } else false },
                    CustomAccessibilityAction("后一天") { if (day < range.last) { day++; true } else false })
            }, contentAlignment = Alignment.CenterStart) {
                Amount(current.value, 36, c.ink, hidden = false, weight = Heavy)
            }
            if (!chart) Gap(24) else {
                val diff = current.value - range.origin
                Box(Modifier.height(24.dp), contentAlignment = Alignment.CenterStart) {
                    AmountText("较期初  " + (if (diff > 0) "+" else "") + money(diff), 14, c.muted, Medium)
                }
                Gap(8)
                WorthPlot(range, day) { day = it }
                Gap(10)
            }
        }
        if (chart) {
            Line()
            Row(Modifier.fillMaxWidth().height(60.dp).padding(horizontal = Design.inset)) {
                for (i in 0..1) Column(Modifier.weight(1f), horizontalAlignment = if (i == 0) Alignment.Start else Alignment.End) {
                    Gap(5)
                    Box(Modifier.height(22.dp), contentAlignment = Alignment.CenterStart) {
                        FitLabel(if (i == 0) "区间最低" else "区间最高", 13, c.muted)
                    }
                    Box(Modifier.height(28.dp), contentAlignment = Alignment.CenterStart) {
                        Amount(if (i == 0) range.low else range.high, 17, c.ink, hidden = false)
                    }
                }
            }
        }
    }
    Gap()
    if (!chart) CardBox {
        ReportEmpty("Calendar", "目前只有当天余额", "有更多日期的记录后即可查看变化。", "返回") { s.pop() }
    } else {
        val basis = when {
            !single -> "按当前账户范围回推，${series.missing} 个未填余额，${series.excluded} 个不计入。"
            b.isCredit(account) -> "负数为待还，正数为溢缴，旧版可用额度不参与计算。"
            else -> "按实际余额回推，留存在原账户的资金只计算一次。"
        }
        val note = if (series.adjusted) "已入账的未来或日期异常流水归到今天。" else ""
        Box(Modifier.height(75.dp).padding(horizontal = 4.dp), contentAlignment = Alignment.CenterStart) {
            T("轻点或横拖查看每日余额。$basis$note", 13, c.muted, lines = 4)
        }
    }
}

@Composable
private fun WorthPlot(range: WorthRange, day: Int, select: (Int) -> Unit) {
    val c = pal
    val measure = rememberTextMeasurer()
    val density = LocalDensity.current
    BoxWithConstraints(Modifier.fillMaxWidth()) {
        val width = maxWidth
        val height = ((width + 64.dp) * .5f).coerceIn(152.dp, 230.dp)
        val left = remember(range, width, density) {
            val style = TextStyle(fontSize = 11.sp, fontWeight = Medium, fontFeatureSettings = "tnum")
            val label = range.ticks.maxOf { measure.measure(it.second, style).size.width }
            minOf(94.dp, width * .34f, with(density) { label.toDp() } + 2.dp) + 12.dp
        }
        val span = width - left - 8.dp
        val trace = remember(c, range, left) {
            Modifier.drawWithCache {
                val x0 = left.toPx()
                val x1 = size.width - 8.dp.toPx()
                val pad = 8.dp.toPx()
                fun y(amount: Long) = pad + (size.height - 2 * pad) * range.y(amount)
                val line = Path()
                var previous = 0f
                for (i in range.indices) {
                    val p = range.series.points[i]
                    val x = x0 + (x1 - x0) * range.x(p.day)
                    val py = y(p.value)
                    if (i == range.start) line.moveTo(x, py)
                    else { line.lineTo(x, previous); line.lineTo(x, py) }
                    previous = py
                }
                val fill = Path().apply {
                    addPath(line)
                    lineTo(x1, size.height)
                    lineTo(x0, size.height)
                    close()
                }
                val stroke = Stroke(2.dp.toPx())
                onDrawBehind {
                    for (i in range.ticks.indices) {
                        val value = range.ticks[i].first
                        val zero = value == 0L && range.low < 0 && range.high > 0
                        drawLine(if (zero) c.muted.copy(.4f) else c.line,
                            Offset(x0, y(value)), Offset(x1, y(value)), (if (zero) 1.dp else .5.dp).toPx())
                    }
                    drawPath(fill, c.tint.copy(if (c.dark) .12f else .075f))
                    drawPath(line, c.tint, style = stroke)
                }
            }
        }
        Column {
            Box(Modifier.fillMaxWidth().height(height).then(trace).plotInput(range, day, {
                val ratio = ((width.value * it - left.value) / span.value).coerceIn(0f, 1f)
                range.first + ((range.last - range.first) * ratio).roundToInt()
            }, select)) {
                for ((value, label) in range.ticks) {
                    Box(Modifier.offset(y = (height - 16.dp) * range.y(value)).width(left - 12.dp).height(16.dp),
                        contentAlignment = Alignment.CenterEnd) { AmountText(label, 11, c.muted, Medium) }
                }
                Canvas(Modifier.fillMaxSize()) {
                    val x = left.toPx() + span.toPx() * range.x(day)
                    val y = 8.dp.toPx() + (size.height - 16.dp.toPx()) * range.y(range.series.points[range.series.index(day)].value)
                    drawLine(c.tint.copy(.36f), Offset(x, 0f), Offset(x, size.height), 1.dp.toPx())
                    drawCircle(c.paper, 6.dp.toPx(), Offset(x, y))
                    drawCircle(c.tint, 4.dp.toPx(), Offset(x, y))
                }
            }
            Row(Modifier.fillMaxWidth().height(26.dp).padding(start = left, end = 8.dp),
                verticalAlignment = Alignment.CenterVertically) {
                FitLabel(range.first.dateText(), 13, c.muted, modifier = Modifier.weight(1f))
                Space(4)
                FitLabel(range.last.dateText(), 13, c.muted, modifier = Modifier.weight(1f), align = TextAlign.End)
            }
        }
    }
}
