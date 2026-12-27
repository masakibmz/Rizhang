package app.shizhang.pocketledger

import androidx.compose.animation.*
import androidx.compose.animation.core.*
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.shape.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.*
import androidx.compose.ui.input.pointer.*
import androidx.compose.ui.layout.*
import androidx.compose.ui.platform.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.*
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*

@Composable
fun RollingAmount(
    value: Long,
    size: Int,
    color: Color = pal.ink,
    modifier: Modifier = Modifier,
    duration: Int = Motion.period,
    center: Boolean = false,
) {
    val hidden = bk.hidden
    val level = motion
    var visible by remember(hidden) { mutableLongStateOf(if (hidden) 0L else value) }
    LaunchedEffect(value, hidden, level) {
        val first = visible
        if (!hidden && first != value && level.full)
            frames(duration) { p ->
                visible =
                    if (p == 1f) value
                    else (first + (value.toDouble() - first) * easeOut(p)).roundToLong()
            }
        else visible = if (hidden) 0 else value
    }
    Amount(
        if (hidden || !level.full) value else visible,
        size,
        color,
        modifier,
        if (center) TextAlign.Center else null,
    )
}

@Composable
internal fun ReportGraph(
    ym: YearMonth,
    annual: Boolean,
    income: Boolean,
    bars: Boolean,
    parts: List<GroupSum>,
    focus: String,
    totalValue: Long,
    move: (YearMonth) -> Unit,
    select: (String) -> Unit,
    open: () -> Unit,
) {
    val b = bk
    val s = rz
    val c = pal
    val level = motion
    val view = LocalView.current
    val kind = if (income) "收入" else "支出"
    var historyEnd by rememberSaveable { mutableStateOf(ym.toString()) }
    val end = YearMonth.parse(historyEnd).let { if (ym > it || ym < it.minusMonths(5)) ym else it }
    LaunchedEffect(end) { historyEnd = end.toString() }
    val dates =
        remember(annual, ym.year, end) {
            if (annual) (1..12).map { YearMonth.of(ym.year, it) }
            else (5 downTo 0).map { end.minusMonths(it.toLong()) }
        }
    val groups =
        remember(b, dates, income, focus) {
            dates.map { m ->
                s.groups(b.period(m.toString()), income).filter {
                    focus.isBlank() || it.name == focus
                }
            }
        }
    val values = remember(groups) { groups.map { month -> month.sumOf { it.cents } } }
    val selected = dates.indexOf(ym).coerceAtLeast(0)
    val active = remember(parts) { parts.filter { it.cents > 0 } }
    val sum = active.sumOf { it.cents }.coerceAtLeast(1)
    val chosen = parts.find { it.name == focus }
    val goal = if (bars) 1f else 0f
    var clock by remember { mutableStateOf(ChartMotion(goal)) }
    LaunchedEffect(goal, level) {
        if (!level.full) {
            clock = ChartMotion(goal)
            return@LaunchedEffect
        }
        if (clock.position == goal) return@LaunchedEffect
        var last = withFrameNanos { it }
        while (clock.position != goal) withFrameNanos {
            clock = clock.advance(goal, (it - last) / 1e9f)
            last = it
        }
    }
    val focusLift = remember { Animatable(0f) }
    LaunchedEffect(focus) {
        focusLift.snapTo(0f)
        focusLift.animateTo(1f, tween(level.ms(Motion.focus)))
    }
    BoxWithConstraints(Modifier.fillMaxWidth()) {
        val w = max(1f, maxWidth.value)
        val h = (.71f * (w + 40)).coerceIn(168f, 300f)
        val scale =
            remember(w, h, values) {
                BarScale(w, h - 104, dates.size, min(0L, values.min()), max(0L, values.max()))
            }
        val columns = remember(scale, values) { values.mapIndexed(scale::bar) }
        val bar = columns[selected]
        val d = LocalDensity.current.density
        val latest by
            rememberUpdatedState<(Offset, Boolean) -> Unit> { pos, tap ->
                if (clock.position == goal) {
                    if (bars) {
                        val idx = (pos.x / d / scale.pitch).toInt().coerceIn(dates.indices)
                        if (idx != selected) {
                            view.pulse()
                            move(dates[idx])
                        } else if (tap) {
                            val rect = columns[idx]
                            val offset =
                                if (values[idx] < 0) (pos.y / d - rect.y) / rect.height
                                else 1 - (pos.y / d - rect.y) / rect.height
                            val same =
                                groups[idx].filter {
                                    if (values[idx] < 0) it.cents < 0 else it.cents > 0
                                }
                            var left = offset * same.sumOf { abs(it.cents) }
                            val key =
                                if (offset in 0f..1f)
                                    same
                                        .firstOrNull {
                                            left -= abs(it.cents)
                                            left <= 0
                                        }
                                        ?.name
                                else null
                            if (key != null) select(if (focus == key) "" else key)
                        }
                    } else {
                        val v = pos / d - Offset(w / 2, h / 2)
                        if (v.getDistance() < h * .255f) {
                            if (tap) open()
                        } else if (v.getDistance() < h * .51f) {
                            var f = ((atan2(v.y, v.x) + 2.5 * PI) % (2 * PI)) / (2 * PI)
                            val key =
                                active
                                    .firstOrNull {
                                        f -= it.cents.toDouble() / sum
                                        f <= 0
                                    }
                                    ?.name
                            if (key != null && (tap || key != focus)) {
                                select(if (key == focus) "" else key)
                                view.pulse()
                            }
                        }
                    }
                }
            }
        Box(
            Modifier.fillMaxWidth().height(h.dp).pointerInput(bars) {
                awaitEachGesture {
                    val down = awaitFirstDown(false)
                    var tapped = false
                    var cancelled = false
                    var last = down.position
                    val moved =
                        withTimeoutOrNull(240L) {
                            while (true) {
                                val e = awaitPointerEvent().changes.first()
                                last = e.position
                                if (e.isConsumed) {
                                    cancelled = true
                                    break
                                }
                                if (!e.pressed) {
                                    tapped = true
                                    break
                                }
                                val delta = e.position - down.position
                                if (delta.getDistance() > viewConfiguration.touchSlop) {
                                    if (abs(delta.x) <= abs(delta.y) * 1.3f) cancelled = true
                                    else e.consume()
                                    break
                                }
                            }
                            true
                        }
                    if (cancelled) return@awaitEachGesture
                    if (tapped) {
                        latest(last, true)
                        return@awaitEachGesture
                    }
                    if (moved == null && bars) return@awaitEachGesture
                    latest(last, false)
                    while (true) {
                        val e = awaitPointerEvent().changes.first()
                        if (!e.pressed) break
                        e.consume()
                        latest(e.position, false)
                    }
                }
            }
        ) {
            val p = clock.position
            val empty = active.isEmpty()
            val unroll = phase(p, .015f, .79f)
            val band = Ribbon(w, h, bar, unroll)
            val labels = phase(p, if (empty) .72f else .79f, 1f)
            val barSet =
                remember(groups, selected) {
                    groups[selected].filter {
                        if (values[selected] < 0) it.cents < 0 else it.cents > 0
                    }
                }
            val pieces = remember(active, barSet) { (active + barSet).distinctBy { it.name } }
            val splits =
                remember(active, barSet) {
                    val dest = max(1L, barSet.sumOf { abs(it.cents) })
                    val a = active.associate { it.name to it.cents.toFloat() / sum }
                    val z = barSet.associate { it.name to abs(it.cents).toFloat() / dest }
                    pieces.map { (a[it.name] ?: 0f) to (z[it.name] ?: 0f) }
                }
            val blend = phase(unroll, .12f, .98f)
            var partStart = 0f
            val spans =
                splits.map { (a, z) ->
                    val from = partStart
                    partStart += mix(a, z, blend)
                    from to partStart
                }
            Canvas(Modifier.fillMaxSize()) {
                scale(d, d, Offset.Zero) {
                    if (empty && p < .52f)
                        drawCircle(
                            c.line,
                            102 * h / 280,
                            Offset(w / 2, h / 2),
                            alpha = 1 - phase(p, 0f, .52f),
                            style = Stroke(44 * h / 280),
                        )
                    drawLine(
                        c.line,
                        Offset(0f, 64 + scale.zero),
                        Offset(w, 64 + scale.zero),
                        .6f,
                        alpha = phase(p, .42f, .82f),
                    )
                    columns.forEachIndexed { index, col ->
                        if (index != selected || empty || barSet.isEmpty()) {
                            val gap = abs(index - selected) * 5f / (dates.size - 1)
                            val rise =
                                if (empty) phase(p, .2f + .03f * gap, .8f + .02f * gap)
                                else phase(p, .65f - .04f * gap, .91f - .018f * gap)
                            if (rise <= 0f) return@forEachIndexed
                            val signed =
                                groups[index].filter {
                                    if (values[index] < 0) it.cents < 0 else it.cents > 0
                                }
                            val amount = signed.sumOf { abs(it.cents) }.coerceAtLeast(1)
                            var y = scale.zero + 64f
                            if (signed.isEmpty())
                                drawRoundRect(
                                    c.line,
                                    Offset(col.x - col.width / 2, col.y),
                                    Size(col.width, 3f),
                                    CornerRadius(2f),
                                    alpha = rise,
                                )
                            for (item in signed) {
                                val length = col.height * rise * abs(item.cents) / amount
                                if (values[index] > 0) y -= length
                                drawRoundRect(
                                    item.color,
                                    Offset(col.x - col.width / 2, y),
                                    Size(col.width, length),
                                    CornerRadius(min(4f, length / 2)),
                                )
                                if (values[index] < 0) y += length
                            }
                        }
                    }
                    for ((i, item) in pieces.withIndex()) {
                        val (u, v) = spans[i]
                        if (v - u < .000001f) continue
                        val path = Path()
                        val n = max(2, ceil((v - u) * 140).toInt())
                        val space =
                            if (pieces.size == 1) 0f
                            else min((v - u) * .06f, .0018f * band.seam(v - u))
                        val lift =
                            if (focus == item.name) focusLift.value * (1 - unroll) * 4f else 0f
                        for (k in 0..n) {
                            val pt =
                                band.point(
                                    mix(u + space, v - space, k.toFloat() / n),
                                    band.edge + lift,
                                )
                            if (k == 0) path.moveTo(pt.x, pt.y) else path.lineTo(pt.x, pt.y)
                        }
                        for (k in n downTo 0) {
                            val pt =
                                band.point(
                                    mix(u + space, v - space, k.toFloat() / n),
                                    -band.edge + lift,
                                )
                            path.lineTo(pt.x, pt.y)
                        }
                        path.close()
                        val a =
                            if (chosen != null && focus != item.name) mix(.29f, 1f, unroll) else 1f
                        drawPath(path, item.color, alpha = a)
                        if (v - u > .018f)
                            drawPath(
                                path,
                                item.color,
                                alpha = a,
                                style = Stroke(1.3f, join = StrokeJoin.Round),
                            )
                    }
                }
            }
            if (p < .15f)
                for ((i, item) in pieces.withIndex()) {
                    val (u, v) = spans[i]
                    if ((v - u) * h < 10) continue
                    val center = band.point((u + v) / 2, 0f)
                    val icon = min(25, (h * .085f).toInt())
                    Tile(
                        item.name,
                        icon,
                        modifier =
                            Modifier.offset((center.x - icon / 2f).dp, (center.y - icon / 2f).dp)
                                .alpha(
                                    (1 - phase(p, 0f, .15f)) *
                                        if (focus.isBlank() || focus == item.name) 1f else .38f
                                ),
                    )
                }
            if (p < .53f)
                Column(
                    Modifier.align(Alignment.Center)
                        .size((h * .51f).dp)
                        .alpha(1 - phase(p, 0f, if (empty) .52f else .255f))
                        .background(c.tint.copy(.045f), CircleShape)
                        .border(.75.dp, c.tint.copy(.1f), CircleShape)
                        .semantics {
                            onClick("查看明细") {
                                open()
                                true
                            }
                        }
                        .padding(horizontal = 6.dp),
                    horizontalAlignment = Alignment.CenterHorizontally,
                    verticalArrangement = Arrangement.Center,
                ) {
                    FitLabel(
                        chosen?.name ?: ((if (annual) "全年" else "本月") + kind),
                        14,
                        c.muted,
                        Medium,
                    )
                    Gap(4)
                    RollingAmount(
                        chosen?.cents ?: totalValue,
                        min(26, (h * .094f).toInt()),
                        c.ink,
                        duration = Motion.focus,
                        center = true,
                    )
                    Gap(4)
                    FitLabel(
                        if (chosen == null) "共 ${parts.sumOf{it.bills.size}} 笔"
                        else
                            (if (!b.hidden) "%.1f%% · ".format(chosen.cents * 100.0 / sum)
                            else "") + "${chosen.bills.size} 笔",
                        13,
                        c.muted,
                    )
                }
            if (p > .45f) {
                Row(Modifier.fillMaxWidth().padding(top = 7.dp).alpha(phase(p, .45f, .93f))) {
                    FitLabel(
                        if (annual) "${ym.year}年" else "近六个月",
                        16,
                        c.ink,
                        Semi,
                        Modifier.weight(1f),
                    )
                    AmountText(
                        "${ym.monthValue}月 · " +
                            focus.ifBlank { kind } +
                            "   " +
                            money(values[selected], b.hidden),
                        14,
                        c.muted,
                        Medium,
                        Modifier.weight(2.4f),
                        TextAlign.End,
                    )
                }
                for ((j, col) in columns.withIndex()) {
                    val x = (col.x - scale.pitch * .5f).dp
                    val slot = Modifier.width(scale.pitch.dp).alpha(labels)
                    if (!b.hidden)
                        AmountText(
                            if (values[j] == 0L) "—" else compact(values[j]),
                            if (annual) 11 else 12,
                            c.muted,
                            Medium,
                            Modifier.offset(x, (col.y - 20).dp)
                                .then(slot)
                                .padding(horizontal = 1.dp),
                            TextAlign.Center,
                        )
                    FitLabel(
                        "${dates[j].monthValue}月",
                        12,
                        if (j == selected) c.tint else c.muted,
                        Medium,
                        Modifier.offset(x, (h - 29).dp)
                            .then(slot)
                            .background(if (j == selected) c.soft else Color.Transparent, round(9))
                            .padding(vertical = 3.dp),
                        TextAlign.Center,
                    )
                }
            }
            if (focus.isNotEmpty())
                IconTap(
                    "CircleX",
                    "清除选择",
                    Modifier.align(Alignment.BottomEnd).offset(y = if (bars) (-32).dp else 0.dp),
                    ink = c.muted,
                ) {
                    select("")
                }
        }
    }
}
