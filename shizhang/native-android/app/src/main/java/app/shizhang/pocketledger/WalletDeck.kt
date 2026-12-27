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
import androidx.compose.ui.input.pointer.util.VelocityTracker
import androidx.compose.ui.layout.*
import androidx.compose.ui.platform.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.unit.*
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*

internal fun deckOrder(
    accounts: List<String>,
    visible: List<String>,
    from: Int,
    to: Int,
): List<String> {
    val next = visible.toMutableList()
    next.add(to, next.removeAt(from))
    val slots = visible.toSet()
    val iterator = next.iterator()
    return accounts.map { if (it in slots) iterator.next() else it }
}

private data class Removal(val name: String, val pose: StackPose)

@Composable
internal fun CardDeck(names: List<String>, front: Int, grid: Boolean, select: (Int) -> Unit) {
    val s = rz
    val b = bk
    val level = motion
    val scope = rememberCoroutineScope()
    val view = LocalView.current
    val density = LocalDensity.current.density
    val latest by rememberUpdatedState(front)
    var broken by remember { mutableStateOf<Removal?>(null) }
    var crack by remember { mutableFloatStateOf(0f) }
    LaunchedEffect(broken) {
        if (broken != null) {
            frames(level.ms(570)) { crack = it }
            broken = null
        }
    }
    BoxWithConstraints(Modifier.fillMaxSize().navigationBarsPadding().padding(bottom = 88.dp)) {
        val w = maxWidth.value
        val room = maxHeight.value
        val layout = remember(w, room, names.size) { WalletLayout(w + 38, room, names.size) }
        val maxScroll = max(0f, ((names.size + 1) / 2) * layout.rowHeight - room)
        var top by remember { mutableFloatStateOf(0f) }
        var scroll by rememberSaveable { mutableFloatStateOf(0f) }
        val scrollState = rememberScrollableState { delta ->
            val old = scroll
            scroll = (scroll - delta / density).coerceIn(0f, maxScroll)
            (old - scroll) * density
        }
        val target = if (grid) 1f else 0f
        val spread by animateFloatAsState(target, tween(level.ms(Motion.period)), label = "展开账户")
        var position by remember(names, grid) { mutableFloatStateOf(front.toFloat()) }
        var grip by remember { mutableFloatStateOf(0f) }
        var job by remember { mutableStateOf<Job?>(null) }
        var pending by remember(names, grid) { mutableIntStateOf(front) }
        var insert by
            remember(names) {
                mutableFloatStateOf(if (s.newCard in names && level.full) 0f else 1f)
            }
        var held by remember(names) { mutableIntStateOf(-1) }
        val settled by
            remember(names, grid) {
                derivedStateOf { spread == 0f && insert == 1f && held < 0 && broken == null }
            }
        val hint = rememberSwipeHint(SwipeHint.Card, names.size, !grid && settled)
        var destination by remember(names) { mutableIntStateOf(-1) }
        var shift by remember { mutableStateOf(Offset.Zero) }
        var finger by remember { mutableStateOf(Offset.Zero) }
        var inTrash by remember { mutableStateOf(false) }
        var visited by remember { mutableStateOf(false) }
        var dragPose by remember { mutableStateOf(StackPose()) }
        val trashY = if (grid) room - 26f else -34f
        fun landed() {
            if (s.foreground) {
                s.sounds.play(2, s.book)
                view.pulse()
            }
        }
        LaunchedEffect(names, grid, layout) {
            job?.cancel()
            val added = names.indexOf(s.newCard)
            if (added >= 0) {
                position = added.toFloat()
                pending = added
                select(added)
                s.newCard = ""
                if (level.full) frames(560) { insert = it }
                insert = 1f
                landed()
            } else {
                insert = 1f
                position = latest.toFloat()
                pending = latest
            }
            if (grid) {
                val y = layout.grid(latest, scroll).y
                if (y < 0 || y > room)
                    scroll = (latest / 2 * layout.rowHeight).coerceIn(0f, maxScroll)
            }
        }
        fun pose(index: Int): StackPose {
            val raw =
                if (insert < 1f) layout.insert(index, layout.wrap(pending), insert)
                else layout.pose(index, position, grip, level.full)
            if (spread == 0f) return raw
            return raw.blend(layout.grid(index, scroll), spread)
        }
        fun hit(p: Offset): Int {
            if (grid) {
                val row = floor((p.y + scroll) / layout.rowHeight).toInt()
                val ix = row * 2 + if (p.x > w / 2) 1 else 0
                return if (ix in names.indices) ix else -1
            }
            for (rank in 0..layout.peers) {
                val index = layout.wrap(layout.anchor(position) - rank)
                val q = pose(index)
                val x = p.x - w / 2 - q.dx
                val y = p.y - q.y
                if (
                    abs(x * cos(q.roll) + y * sin(q.roll)) <= w * q.scale / 2 &&
                        abs(y * cos(q.roll) - x * sin(q.roll)) <= w * q.scale / (2 * PassRatio)
                )
                    return index
            }
            return -1
        }
        fun open(i: Int) {
            if (i !in names.indices || s.stack.isNotEmpty() || held >= 0) return
            val p = pose(i)
            s.open("accountInfo", names[i], WalletFlight(p, w, top, room, grid))
        }
        fun settle(goal: Int, speed: Float, origin: Int) {
            job?.cancel()
            pending = goal
            job =
                scope.launch {
                    val glide = CardGlide(position, goal, speed, layout.stride)
                    var cue = layout.wrap(goal) != layout.wrap(origin)
                    frames(if (level.full) glide.duration else 0) { t ->
                        position = glide.at(t)
                        if (cue && glide.landed(t)) {
                            cue = false
                            landed()
                        }
                    }
                    pending = layout.wrap(goal)
                    position = pending.toFloat()
                    select(pending)
                }
        }
        fun updateDrag() {
            if (held < 0) return
            val next =
                when {
                    grid ->
                        (floor((finger.y + scroll) / layout.rowHeight).toInt() * 2 +
                                if (finger.x > w / 2) 1 else 0)
                            .coerceIn(names.indices)
                    else -> {
                        val delta = round(-shift.y / max(34f, layout.band)).toInt()
                        (held + delta).coerceIn(names.indices)
                    }
                }
            val hover = abs(finger.y - trashY) < 43 && abs(finger.x - w / 2) < 108
            if (hover != inTrash || destination != next) view.pulse()
            inTrash = hover
            visited = visited || hover
            destination = next
        }
        LaunchedEffect(held, grid, maxScroll) {
            if (held < 0 || !grid) return@LaunchedEffect
            var last = withFrameNanos { it }
            while (isActive) {
                val now = withFrameNanos { it }
                val dt = ((now - last) / 1e9f).coerceIn(0f, .1f)
                last = now
                val step =
                    ((finger.y - room + 42).coerceAtLeast(0f) + min(0f, finger.y - 42)).coerceIn(
                        -60f,
                        60f,
                    )
                if (step != 0f && !inTrash) {
                    scroll = (scroll + step * 8f * dt).coerceIn(0f, maxScroll)
                    updateDrag()
                }
            }
        }
        fun release(drop: Boolean) {
            val from = held
            held = -1
            if (!drop || from !in names.indices) return
            val account = names[from]
            if (inTrash) {
                val source = pose(from)
                s.ask("移出「${b.accountName(account)}」？", "历史账单将保留，可在设置中恢复账户。", "移出钱包", true) {
                    s.change(
                        "已移出钱包",
                        after = {
                            if (level.full) {
                                crack = 0f
                                broken = Removal(account, source)
                            }
                            s.sounds.play(3, s.book)
                            view.pulse(Pulse.Warn)
                        },
                    ) {
                        setRemoved(account, true)
                    }
                }
            } else if (!visited && destination in names.indices && destination != from) {
                val order = deckOrder(b.accounts, names, from, destination)
                s.change("排序已保存", after = { landed() }) {
                    raw.patched("cardOrder" to (order + removed).array())
                }
            }
            inTrash = false
        }
        val gesture =
            Modifier.pointerInput(layout, names, grid, level, b) {
                try {
                    awaitEachGesture {
                        val down = awaitFirstDown(false)
                        if (!grid) hint.dismiss()
                        if (spread != target || insert < 1f) return@awaitEachGesture
                        val p = down.position / density
                        val source = hit(p)
                        val grabbed = job?.isActive == true
                        job?.cancel()
                        val start = position
                        val origin = layout.anchor(start)
                        val tracker = VelocityTracker()
                        tracker.addPosition(down.uptimeMillis, down.position)
                        var axis = 0
                        var cancelled = false
                        var released = false
                        if (!grabbed) grip = (p.x - w / 2) / max(1f, w / 2)
                        val heldTime =
                            withTimeoutOrNull(320L) {
                                while (true) {
                                    val e = awaitPointerEvent()
                                    val c = e.changes.first()
                                    if (c.isConsumed || e.changes.size != 1) {
                                        cancelled = true
                                        break
                                    }
                                    if (!c.pressed) {
                                        released = true
                                        break
                                    }
                                    if (
                                        (c.position - down.position).getDistance() >
                                            viewConfiguration.touchSlop
                                    ) {
                                        if (grid) {
                                            cancelled = true
                                            break
                                        }
                                        axis =
                                            if (
                                                abs(c.position.x - down.position.x) >
                                                    abs(c.position.y - down.position.y)
                                            )
                                                1
                                            else 2
                                        c.consume()
                                        break
                                    }
                                }
                                true
                            }
                        if (heldTime == null && source >= 0) {
                            held = source
                            destination = source
                            shift = Offset.Zero
                            finger = p
                            dragPose = pose(source)
                            visited = false
                            inTrash = false
                            view.pulse(Pulse.Light)
                        }
                        if (!cancelled && !released)
                            while (true) {
                                val e = awaitPointerEvent()
                                val c = e.changes.first()
                                if (e.changes.size != 1) {
                                    cancelled = true
                                    break
                                }
                                tracker.addPosition(c.uptimeMillis, c.position)
                                c.consume()
                                if (!c.pressed) break
                                val d = (c.position - down.position) / density
                                if (held >= 0) {
                                    finger = c.position / density
                                    shift = d
                                    updateDrag()
                                } else if (!grid) {
                                    position = layout.drag(start, if (axis == 1) d.x else d.y)
                                }
                            }
                        if (held >= 0) release(!cancelled)
                        else if (!grid && (axis != 0 || grabbed)) {
                            val v = tracker.calculateVelocity()
                            val speed = -(if (axis == 1) v.x else v.y) / density
                            settle(
                                if (cancelled) pending
                                else layout.landing(start, position, speed, pending),
                                speed,
                                origin,
                            )
                        } else if (released && !cancelled && source >= 0) open(source)
                    }
                } finally {
                    held = -1
                }
            }
        val sourcePage = s.sheets.layers.firstOrNull { it.item is WalletFlight }
        val center by remember(names, grid, layout) { derivedStateOf { layout.anchor(position) } }
        val isMini by remember { derivedStateOf { spread > .60f } }
        val visible by
            remember(layout, grid, names) {
                derivedStateOf {
                    buildSet {
                        for (i in -layout.peers - 1..1) add(layout.wrap(center + i))
                        if (spread > 0f || grid) {
                            val start =
                                (floor(scroll / layout.rowHeight).toInt() - 1).coerceAtLeast(0) * 2
                            val end = (ceil((scroll + room) / layout.rowHeight).toInt() + 1) * 2
                            for (i in start until min(names.size, end)) add(i)
                        }
                        if (held >= 0) add(held)
                    }
                }
            }
        Box(
            Modifier.fillMaxSize()
                .onGloballyPositioned { top = it.positionInRoot().y / density }
                .then(
                    if (grid) Modifier.scrollable(scrollState, Orientation.Vertical) else Modifier
                )
                .then(gesture)
                .drawWithContent {
                    if (grid && held < 0) clipRect { this@drawWithContent.drawContent() }
                    else drawContent()
                }
        ) {
            for (i in visible) key(names[i]) {
                val name = names[i]
                val turn = sourcePage?.takeIf { level.full && it.key == name }
                val dragging = held == i
                val slot =
                    when {
                        held < 0 || dragging -> i
                        i in destination until held -> i + 1
                        i > held && i <= destination -> i - 1
                        else -> i
                    }
                val frame =
                    remember(layout, grid, names, slot, dragging, level) {
                        derivedStateOf {
                            val v = pose(slot)

                            if (!dragging) v
                            else
                                dragPose.copy(
                                    dx = dragPose.dx + shift.x,
                                    y = dragPose.y + shift.y,
                                    alpha = 1f,
                                    pitch =
                                        if (level.full) (shift.y * .001f).coerceIn(-.19f, .19f)
                                        else 0f,
                                    yaw =
                                        if (level.full) (-shift.x * .001f).coerceIn(-.13f, .13f)
                                        else 0f,
                                    face = 1f,
                                    lift = 1f,
                                    scale = dragPose.scale * 1.04f,
                                )
                        }
                    }
                val shown by remember(frame) { derivedStateOf { frame.value.alpha > 0f } }
                val peek by remember(frame) { derivedStateOf { frame.value.face < .45f } }
                if (shown) {
                    val cardWidth = if (isMini) layout.mini else w
                    val z =
                        if (dragging) 20f
                        else if (i == layout.wrap(center)) 10f else 5f - layout.wrap(center - slot)
                    Box(
                        Modifier.align(Alignment.TopCenter)
                            .zIndex(z)
                            .wrapContentSize(Alignment.TopCenter, unbounded = true)
                            .width(cardWidth.dp)
                            .aspectRatio(PassRatio)
                            .graphicsLayer {
                                val p =
                                    if (turn == null) frame.value
                                    else (turn.item as WalletFlight).inDeck(turn, density)
                                applyPose(p.copy(scale = p.scale * w / max(1f, cardWidth)))
                                if (i == front) {
                                    val direction = if (names.size == 2 && front == 1) 1 else -1
                                    translationX += direction * hint.nudge * 9.dp.toPx()
                                }
                                shadowElevation = (4 + 4 * p.face + 8 * p.lift).dp.toPx()
                                shape = round(if (isMini) 16 else 22)
                                clip = true
                                spotShadowColor = Color.Black.copy(.35f + p.lift * .3f)
                            }
                            .semantics {
                                onClick("查看账户") {
                                    open(i)
                                    true
                                }
                            }
                    ) {
                        Pass(
                            name,
                            Modifier.fillMaxWidth(),
                            mini = isMini,
                            peek = !isMini && peek,
                            outerShadow = true,
                            peekHeight = layout.headingHeight,
                        )
                        Box(
                            Modifier.fillMaxSize().glint {
                                if (turn == null) frame.value
                                else (turn.item as WalletFlight).inDeck(turn, density)
                            }
                        )
                    }
                }
            }
            val bottom = layout.base + layout.h / 2
            val hintY = if (room >= bottom + 34f) bottom + 6f else layout.base - 22f
            SwipeHintLabel(
                hint,
                Modifier.align(Alignment.TopCenter)
                    .offset(y = hintY.dp)
                    .zIndex(11f)
                    .widthIn(max = (w - 8).coerceAtLeast(1f).dp),
            )
            broken?.let { part ->
                Pass(
                    part.name,
                    Modifier.align(Alignment.TopCenter)
                        .fillMaxWidth()
                        .zIndex(21f)
                        .graphicsLayer { applyPose(part.pose) }
                        .shatter { crack },
                )
            }
            if (held >= 0)
                Box(
                    Modifier.align(Alignment.TopCenter)
                        .offset(y = (trashY - 25).dp)
                        .zIndex(22f)
                        .background(if (inTrash) pal.red else pal.floating, CircleShape)
                        .padding(horizontal = 22.dp, vertical = 13.dp)
                ) {
                    FitLabel(
                        if (inTrash) "松开确认移出" else "拖到这里移出钱包",
                        16,
                        if (inTrash) Color.White else pal.red,
                        Semi,
                    )
                }
        }
    }
}
