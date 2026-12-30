package app.shizhang.pocketledger

import androidx.compose.animation.*
import androidx.compose.animation.core.*
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.shape.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.*
import androidx.compose.ui.input.pointer.*
import androidx.compose.ui.input.pointer.util.VelocityTracker
import androidx.compose.ui.layout.*
import androidx.compose.ui.platform.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.unit.*
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*

internal fun pinchProgress(start: Float, scale: Float, month: Boolean) =
    fraction(start + (1 - scale) * if (month) 1.95f else 2.2f)

internal data class DayPosition(val mode: Int, val item: Int, val offset: Int, val calendar: Int)
internal data class CalendarCell(
    val coords: LayoutCoordinates,
    val calendarIconY: Float,
    val anchor: Offset?,
)

internal class DayFlight(
    initial: Int,
    val lines: LazyListState = LazyListState(),
    val gridScroll: ScrollState = ScrollState(0),
) {
    private var saved: DayPosition? = null

    fun begin(mode: Int) {
        if (saved == null) saved = DayPosition(mode, lines.firstVisibleItemIndex,
            lines.firstVisibleItemScrollOffset, gridScroll.value)
    }

    fun finish(mode: Int) {
        val restore = saved?.takeIf { it.mode == mode }
        saved = null
        if (restore != null) {
            if (lines.firstVisibleItemIndex != restore.item || lines.firstVisibleItemScrollOffset != restore.offset)
                lines.requestScrollToItem(restore.item, restore.offset)
            gridScroll.dispatchRawDelta((restore.calendar - gridScroll.value).toFloat())
        }
        destination = mode
        q = mode.toFloat()
        pinching = false
        focus = null
        target = Offset.Zero
    }

    fun dispose(mode: Int) {
        finish(mode)
        icons.clear()
        cells.clear()
        root = null
        monthly = null
        daily = null
        panelOrigin = Offset.Zero
    }

    var q by mutableFloatStateOf(initial.toFloat())
    var pinching by mutableStateOf(false)
    var destination by mutableIntStateOf(initial)
    var focus by mutableStateOf<LocalDate?>(null)
    var root by mutableStateOf<LayoutCoordinates?>(null)
    var daily by mutableStateOf<LayoutCoordinates?>(null)
    var monthly by mutableStateOf<LayoutCoordinates?>(null)
    val icons = mutableStateMapOf<String, Pair<Bill, LayoutCoordinates>>()
    val cells = mutableStateMapOf<LocalDate, CalendarCell>()
    var target by mutableStateOf(Offset.Zero)
    var panelOrigin by mutableStateOf(Offset.Zero)
    val active by derivedStateOf { pinching || q != destination.toFloat() }

    fun point(parent: LayoutCoordinates?, child: LayoutCoordinates?, y: Float? = null): Offset? {
        if (parent?.isAttached != true || child?.isAttached != true) return null
        return parent.localPositionOf(
            child,
            Offset(child.size.width * .5f, y ?: child.size.height * .5f),
        )
    }

    fun nearest(p: Offset): LocalDate? =
        cells.entries.filter { it.value.coords.isAttached }
            .minByOrNull {
                point(root, it.value.coords)?.minus(p)?.getDistanceSquared() ?: Float.MAX_VALUE
            }
            ?.key
}

internal val LocalFlight = staticCompositionLocalOf<DayFlight?> { null }

@Composable
internal fun Modifier.flightCell(day: LocalDate, iconY: Dp): Modifier {
    val flight = LocalFlight.current ?: return this
    val y = with(LocalDensity.current) { iconY.toPx() }
    val owner = remember(flight, day) { arrayOfNulls<LayoutCoordinates>(1) }
    DisposableEffect(flight, day) {
        onDispose { if (flight.cells[day]?.coords === owner[0]) flight.cells.remove(day) }
    }
    return onGloballyPositioned {
        owner[0] = it
        // Capture after placement so a reveal uses the new scroll offset, even if
        // Compose retained the same LayoutCoordinates for this date.
        flight.cells[day] = CalendarCell(it, y, flight.point(flight.monthly, it, y))
    }
}

@Composable
internal fun Modifier.flightIcon(r: Bill, timeline: Boolean): Modifier {
    val flight = LocalFlight.current
    if (!timeline || flight == null) return this
    DisposableEffect(flight, r.id) { onDispose { flight.icons.remove(r.id) } }
    return onGloballyPositioned { flight.icons[r.id] = r to it }
        .graphicsLayer { alpha = if (flight.active && flight.target != Offset.Zero) 0f else 1f }
}

@Composable
internal fun Modifier.flightPanel(calendar: Boolean): Modifier {
    val flight = LocalFlight.current ?: return this
    DisposableEffect(flight, calendar) {
        onDispose { if (calendar) flight.monthly = null else flight.daily = null }
    }
    return onPlaced {
            if (!calendar)
                flight.panelOrigin =
                    flight.root
                        ?.takeIf { parent -> parent.isAttached }
                        ?.localPositionOf(it, Offset.Zero) ?: Offset.Zero
        }
        .graphicsLayer {
            val t = flight.q
            val anchor = flight.target
            transformOrigin =
                if (anchor != Offset.Zero && size.width > 0 && size.height > 0)
                    TransformOrigin(
                        fraction(anchor.x / size.width),
                        fraction(anchor.y / size.height),
                    )
                else TransformOrigin.Center
            alpha = if (calendar) fraction((t - .24f) * 1.39f) else fraction(1 - t * 1.85f)
            scaleX = if (calendar) 1 + .9f * (1 - t) * (1 - t) else 1 - .32f * t
            scaleY = scaleX
        }
        .onPlaced { if (calendar) flight.monthly = it else flight.daily = it }
        .clip(ContinuousCorner(Design.card.toFloat(), topOnly = true))
}

@Composable
private fun FlightIcons(flight: DayFlight, date: LocalDate) {
    val grid = flight.monthly ?: return
    val list = flight.daily ?: return
    if (!grid.isAttached || !list.isAttached || flight.root?.isAttached != true) return
    val cell = flight.cells[date] ?: return
    if (!cell.coords.isAttached) return
    val anchor = cell.anchor ?: flight.point(grid, cell.coords, cell.calendarIconY) ?: return
    val origin = flight.panelOrigin
    SideEffect { flight.target = anchor }
    val visible =
        flight.icons.values
            .mapNotNull { (bill, coords) ->
                val start = flight.point(list, coords) ?: return@mapNotNull null
                if (start.y !in 0f..list.size.height.toFloat()) null else bill to start
            }
            .sortedBy { it.second.y }
    Box(
        Modifier.fillMaxWidth()
            .offset { IntOffset(0, origin.y.roundToInt()) }
            .height(with(LocalDensity.current) { list.size.height.toDp() })
            .clip(ContinuousCorner(Design.card.toFloat(), topOnly = true))
    ) {
        visible.forEachIndexed { i, (row, start) ->
            Tile(
                row.label,
                39,
                row.category,
                Modifier.graphicsLayer {
                    val t = fraction(flight.q * (1 + i * .015f))
                    val dx = if (visible.size > 1) (if (i == 0) -5 else 5).dp.toPx() else 0f
                    translationX = mix(start.x, anchor.x + dx, t) - size.width / 2
                    translationY = mix(start.y, anchor.y, t) - size.height / 2
                    scaleX = mix(1f, 18f / 39f, t)
                    scaleY = scaleX
                    alpha = fraction((1 - t) * 5)
                },
            )
        }
    }
}

@Composable
fun LedgerTabs() {
    val s = rz
    val level = motion
    val lines = rememberLazyListState()
    val grid = rememberScrollState()
    val flight = remember { DayFlight(s.ledgerMode, lines, grid) }
    val visible = s.foreground && s.navigation.top == null
    DisposableEffect(flight) { onDispose { flight.dispose(s.ledgerMode) } }
    val holder = androidx.compose.runtime.saveable.rememberSaveableStateHolder()
    val target = s.ledgerMode
    val active = flight.active || target != flight.destination
    LaunchedEffect(target, flight.pinching, level, visible) {
        if (!visible) {
            flight.finish(target)
            return@LaunchedEffect
        }
        if (flight.pinching) return@LaunchedEffect
        if (target != flight.destination) flight.begin(flight.destination)
        flight.destination = target
        val start = flight.q
        if (start != target.toFloat()) {
            if (level.full)
                frames(max(Motion.fade, (abs(target - start) * Motion.period).roundToInt())) {
                    flight.q = mix(start, target.toFloat(), easeOut(it))
                }
        }
        flight.finish(target)
    }
    Box(
        Modifier.fillMaxSize()
            .clipToBounds()
            .onPlaced { flight.root = it }
            .pointerInput(flight, level, visible) {
                if (!visible) return@pointerInput
                awaitEachGesture {
                    try {
                        awaitFirstDown(false)
                        if (s.busy) return@awaitEachGesture
                        var zoom = 1f
                        var from = 0
                        var start = 0f
                        while (true) {
                            val event = awaitPointerEvent(PointerEventPass.Initial)
                            val fingers = event.changes.filter { it.pressed }
                            if (fingers.size < 2) {
                                if (flight.pinching) {
                                    val change = event.type == PointerEventType.Release && abs(flight.q - from) > .35f
                                    if (change) {
                                        s.day = flight.focus ?: s.day
                                        if (from == 1) s.tickets.filter = "全部"
                                        else s.tickets.selectForMonth(s.book, s.day)
                                        s.calendar = from == 0
                                    }
                                    flight.pinching = false
                                    break
                                }
                                if (fingers.isEmpty()) break
                                continue
                            }
                            if (!flight.pinching) {
                                from = s.ledgerMode
                                flight.begin(from)
                                start = flight.q
                                val center = (fingers[0].position + fingers[1].position) * .5f
                                flight.focus =
                                    if (from == 1) flight.nearest(center) ?: s.day else s.day
                                flight.pinching = true
                            }
                            zoom *= event.calculateZoom()
                            flight.q = pinchProgress(start, zoom, from == 1)
                            event.changes.forEach { it.consume() }
                        }
                    } finally {
                        if (flight.pinching) flight.finish(s.ledgerMode)
                    }
                }
            }
    ) {
        CompositionLocalProvider(LocalFlight provides flight) {
            for (index in 0..1) if (active || index == target)
                key(index) {
                    holder.SaveableStateProvider(index) {
                        Box(
                            Modifier.fillMaxSize()
                                .zIndex(if (index == 0) 1f else 0f)
                                .then(
                                    if (index != target) Modifier.clearAndSetSemantics {}
                                    else Modifier
                                )
                        ) {
                            DatePager(index == 1, flight.focus ?: s.day)
                        }
                    }
                }
            if (active)
                Box(Modifier.fillMaxSize().zIndex(3f).pointerInput(Unit) { detectTapGestures {} }) {
                    if (level.full) FlightIcons(flight, flight.focus ?: s.day)
                }
        }
    }
}

@Composable
private fun DatePager(calendar: Boolean, day: LocalDate) {
    val s = rz
    val level = motion
    val scope = rememberCoroutineScope()
    val flight = LocalFlight.current
    var x by remember { mutableFloatStateOf(0f) }
    var job by remember { mutableStateOf<Job?>(null) }
    val direction by remember { derivedStateOf { if (x == 0f) 0 else if (x < 0) 1 else -1 } }
    fun next(i: Int) = if (calendar) day.plusMonths(i.toLong()) else day.plusDays(i.toLong())
    fun commit(i: Int) {
        if (i != 0) {
            s.day = next(i)
            if (calendar) s.tickets.monthId = "" else s.tickets.dayId = ""
        }
        x = 0f
    }
    LaunchedEffect(flight?.pinching, day) {
        if (flight?.pinching == true || job?.isActive == true) {
            job?.cancel()
            x = 0f
        }
    }
    Box(
        Modifier.fillMaxSize().pointerInput(calendar, day, level) {
            awaitEachGesture {
                val down = awaitFirstDown(false)
                val tracker = VelocityTracker()
                tracker.addPosition(down.uptimeMillis, down.position)
                var dragging = false
                var cancelled = false
                var start = 0f
                val w = max(1, size.width)
                while (true) {
                    val event = awaitPointerEvent()
                    val c = event.changes.first()
                    if (c.isConsumed || event.changes.size != 1 || flight?.pinching == true) {
                        cancelled = true
                        break
                    }
                    tracker.addPosition(c.uptimeMillis, c.position)
                    if (!c.pressed) break
                    val delta = c.position - down.position
                    if (!dragging) {
                        if (delta.getDistance() < viewConfiguration.touchSlop) continue
                        if (abs(delta.x) <= 1.12f * abs(delta.y)) break
                        dragging = true
                        job?.cancel()
                        start = x
                    }
                    c.consume()
                    x = (start + delta.x / w).coerceIn(-1f, 1f)
                }
                if (dragging) {
                    val v = tracker.calculateVelocity().x
                    val step =
                        if (cancelled) 0 else pageIntent(x * w / density, v / density, w / density)
                    val goal = -step.toFloat()
                    val initial = x
                    val distance = abs(goal - initial)
                    val speed = if ((goal - initial) * v > 0f) abs(v) / w else 0f
                    val duration =
                        min(
                            .135f + .18f * distance,
                            if (speed > 0) max(.11f, 2.7f * distance / speed) else 1f,
                        )
                    job =
                        scope.launch {
                            if (level.full && flight?.pinching != true)
                                frames((duration * 1000).toInt()) { t ->
                                    x =
                                        mix(
                                            initial,
                                            goal,
                                            glideAt(t, speed * duration / max(.001f, distance)),
                                        )
                                }
                            commit(step)
                        }
                }
            }
        }
    ) {
        Box(Modifier.fillMaxSize().graphicsLayer { translationX = x * size.width }) {
            HomeScreen(calendar, day, settled = direction == 0)
        }
        if (direction != 0 && level.full)
            CompositionLocalProvider(LocalFlight provides null) {
                Box(
                    Modifier.fillMaxSize()
                        .graphicsLayer { translationX = (x + direction) * size.width }
                        .clearAndSetSemantics {}
                ) {
                    HomeScreen(calendar, next(direction))
                }
            }
    }
}
