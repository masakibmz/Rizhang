package app.shizhang.pocketledger

import androidx.compose.animation.*
import androidx.compose.animation.core.*
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.*
import androidx.compose.ui.input.pointer.*
import androidx.compose.ui.platform.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.*
import java.time.*
import kotlinx.coroutines.launch
import kotlin.math.*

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
internal fun GraphAmount(graph: ReportMotion, index: Int, size: Int, color: Color, modifier: Modifier,
    align: TextAlign = TextAlign.Center) {
    val value by remember(graph, index) { derivedStateOf { graph.amount(index) } }
    Amount(value, size, color, modifier, align, weight = if (size > 21) Heavy else Bold)
}

@Composable
private fun Modifier.chartInput(
    graph: ReportMotion, dates: List<YearMonth>, bars: Boolean, selection: ReportSelection,
    change: (ReportSelection) -> Unit, open: () -> Unit,
): Modifier {
    val current by rememberUpdatedState(selection)
    val send by rememberUpdatedState(change)
    val detail by rememberUpdatedState(open)
    val view = LocalView.current
    val enabled = rz.foreground && LocalWindowInfo.current.isWindowFocused && rz.navigation.top == null
    return pointerInput(graph, dates, bars, enabled) {
        if (!enabled) return@pointerInput
        val annual = dates.size == 12
        val d = density.toDouble()
        awaitEachGesture {
            val down = awaitFirstDown(false)
            if (graph.switching || down.isConsumed) return@awaitEachGesture
            val pan = ReportPan(current)
            fun apply(next: ReportSelection) {
                if (pan.current == next) return
                pan.current = next
                send(next)
                view.pulse()
            }
            fun point(p: Offset, tap: Boolean, inner: Double) {
                val x = p.x / d
                val y = p.y / d
                if (bars) {
                    val key = if (tap) graph.barPartAt(x, y) else null
                    apply(pan.current.column(dates[graph.column(x)], annual, key))
                } else if (tap && (x - graph.w / 2).pow(2) + (y - graph.h / 2).pow(2) < graph.h * graph.h * .065) {
                    detail()
                } else {
                    val key = graph.sectorAt(x, y, inner) ?: return
                    apply(pan.current.copy(focus = if (tap && key == pan.current.focus) "" else key))
                }
            }
            val ring = !bars && graph.sectorAt(down.position.x / d, down.position.y / d, 70.0) != null
            var last = down.position
            var tapped = false
            var cancelled = true
            var moved = false
            try {
                suspend fun AwaitPointerEventScope.waitForIntent() {
                    while (true) {
                        val e = awaitPointerEvent().changes.singleOrNull() ?: break
                        if (e.id != down.id || e.isConsumed || graph.switching) break
                        last = e.position
                        if (!e.pressed) {
                            tapped = true
                            e.consume()
                            break
                        }
                        val delta = last - down.position
                        if (delta.getDistance() > if (ring) 8.dp.toPx() else viewConfiguration.touchSlop) {
                            if ((bars || ring) && abs(delta.x) > 1.3 * abs(delta.y)) {
                                moved = true
                                e.consume()
                            }
                            break
                        }
                    }
                }
                val timedOut = if (ring) withTimeoutOrNull(240L) { waitForIntent() } == null
                    else { waitForIntent(); false }
                if (tapped) {
                    point(last, true, 70.0)
                    cancelled = false
                    return@awaitEachGesture
                }
                if (!timedOut && !moved) return@awaitEachGesture
                val grip = last
                point(grip, false, if (moved) 48.0 else 70.0)
                while (true) {
                    val e = awaitPointerEvent().changes.singleOrNull() ?: break
                    if (e.id != down.id || e.isConsumed || graph.switching) break
                    e.consume()
                    if (!e.pressed) {
                        if (bars) point(e.position, false, 48.0)
                        else if (!moved && pan.current == pan.original) apply(pan.current.copy(focus = ""))
                        cancelled = false
                        break
                    }
                    val shift = e.position - grip
                    if (abs(shift.x) > 6 * d || abs(shift.y) > 6 * d) moved = true
                    if (moved) point(e.position, false, 48.0)
                }
            } finally {
                // Also runs on ACTION_CANCEL, a second finger, mode change or losing the page.
                val final = pan.finish(cancelled)
                if (final != pan.current) send(final)
            }
        }
    }
}

@Composable
internal fun ReportGraph(
    graph: ReportMotion, target: ReportTarget, dates: List<YearMonth>, bars: Boolean,
    selection: ReportSelection, change: (ReportSelection) -> Unit, open: () -> Unit,
) {
    val s = rz
    val b = bk
    val c = pal
    val animate = motion.full && s.foreground && s.navigation.top == null
    val painter = remember(graph, c) { ReportPainter(graph, c) }
    LaunchedEffect(graph, painter, target, bars, animate) {
        graph.redirect(target, bars, animate, System.nanoTime())
        launch { painter.bind(s) }
        while (graph.running) withFrameNanos { graph.tick(it) }
    }
    val annual = dates.size == 12
    val income = target.summary.income
    val kind = if (income) "收入" else "支出"
    val chosen = selection.focus.isNotEmpty()
    val name = if (chosen) b.categoryName(kind, "", selection.focus) else kind
    val label = if (chosen) name else (if (annual) "全年" else "本月") + kind
    val count = when {
        chosen && target.amount > 0 -> "%.1f%% · %d 笔 ›".format(java.util.Locale.ROOT,
            100 * target.amount.toDouble() / target.summary.total, target.count)
        target.count > 0 -> "共 ${target.count} 笔 ›"
        else -> "暂无记录"
    }
    val w = graph.w.dp
    val h = graph.h.dp
    val diameter = h * .51f
    val ym = selection.month
    val date = if (annual) "${ym.monthValue}月" else "${ym.year}年${ym.monthValue}月"
    val note = "$date · $name  " + money(target.columns[target.cursor].amount, b.hidden)
    Box(Modifier.fillMaxWidth().height(h).chartInput(graph, dates, bars, selection, change, open)) {
        Canvas(Modifier.fillMaxSize()) {
            graph.revision
            val canvas = drawContext.canvas.nativeCanvas
            canvas.save()
            canvas.scale(density, density)
            painter.draw(canvas)
            canvas.restore()
        }
        Box(Modifier.align(Alignment.Center).size(diameter).graphicsLayer {
            graph.revision
            alpha = graph.dial.toFloat()
            scaleX = .9f + .1f * alpha
            scaleY = scaleX
        }.background(c.tint.copy(.045f), CircleShape).border(.75.dp, c.tint.copy(.10f), CircleShape)
            .then(if (bars) Modifier.clearAndSetSemantics {} else Modifier.semantics {
                onClick("查看明细") { open(); true }
            }), contentAlignment = Alignment.Center) {
            Box(Modifier.offset(y = (-32).dp).fillMaxWidth(.86f).height(22.dp), contentAlignment = Alignment.Center) {
                FitLabel(label, 14, if (chosen) c.ink else c.muted, Medium)
            }
            Box(Modifier.fillMaxWidth(.95f).height(42.dp), contentAlignment = Alignment.Center) {
                GraphAmount(graph, 0, min(26, (diameter.value * .185).roundToInt()),
                    if (income) c.income else c.expense, Modifier.fillMaxWidth())
            }
            Box(Modifier.offset(y = 31.dp).fillMaxWidth(.88f).height(22.dp), contentAlignment = Alignment.Center) {
                FitLabel(count, 13, c.muted)
            }
        }
        Box(Modifier.fillMaxSize().then(if (bars) Modifier else Modifier.clearAndSetSemantics {})) {
            Row(Modifier.offset(3.dp, 6.dp).height(26.dp).graphicsLayer {
                graph.revision
                alpha = graph.title.toFloat()
            }, verticalAlignment = Alignment.CenterVertically) {
                FitLabel(if (annual) "${ym.year}年" else "近六个月", 16, c.ink, Semi, Modifier.width(w * .32f))
                Space(6)
                AmountText(note, 14, c.muted, Medium, Modifier.width(w * .68f - 12.dp), TextAlign.End)
            }
            val pitch = w / dates.size
            val scale = remember(graph, target.columns) { target.scale(graph.w, graph.h) }
            for (j in dates.indices) {
                val frame = graph.frames[j]
                val active = j == target.cursor
                val color = if (active) c.tint else c.muted
                val slot = Modifier.offset(x = pitch * j + 1.dp).width(pitch - 2.dp)
                Box(slot.height(24.dp).graphicsLayer {
                    graph.revision
                    alpha = frame.visible.toFloat()
                    translationY = (h.value - 30 + 3 * (1 - alpha)) * density
                }.background(if (active) c.soft else Color.Transparent, round(8)), contentAlignment = Alignment.Center) {
                    FitLabel("${dates[j].monthValue}月", if (!annual) 13 else if (graph.w < 335) 10 else 12, color, Semi)
                }
                Box(slot.height(21.dp).graphicsLayer {
                    graph.revision
                    alpha = frame.visible.toFloat()
                    translationY = (frame.y - 26.5 + 4 * (1 - alpha)).toFloat() * density
                }.clipToBounds(), contentAlignment = Alignment.Center) {
                    val text = shortBar(target.columns[j].amount, annual, b.hidden)
                    if (b.hidden) AmountText(text, if (annual) 11 else 12, color, Medium)
                    else key(b.hidden) {
                        val level = motion
                        val up = remember(graph, target.columns) { scale.bar(j, target.columns[j].amount).y <= frame.y }
                        AnimatedContent(text, transitionSpec = {
                            val dir = if (up) -1 else 1
                            if (level.full) slideInVertically(tween(Motion.tap)) { dir * it } togetherWith
                                slideOutVertically(tween(Motion.tap)) { -dir * it }
                            else fadeIn(tween(level.ms(Motion.tap))) togetherWith fadeOut(tween(level.ms(Motion.tap)))
                        }, contentAlignment = Alignment.Center, label = "柱顶金额") {
                            AmountText(it, if (annual) 11 else 12, color, Medium, Modifier.fillMaxWidth(), TextAlign.Center)
                        }
                    }
                }
            }
        }
        if (chosen) Box(Modifier.align(Alignment.BottomEnd).offset((-2).dp, (-10).dp)
            .size(40.dp).graphicsLayer { graph.revision; alpha = graph.dial.toFloat() }
            .clip(CircleShape).background(c.muted.copy(.10f))
            .then(if (bars) Modifier else Modifier.hit("清除选择") {
                if (!graph.switching) change(selection.copy(focus = ""))
            }), contentAlignment = Alignment.Center) { Glyph("X", 13, c.ink) }
    }
}
