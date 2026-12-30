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
import androidx.compose.ui.graphics.layer.drawLayer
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
    order: WalletOrder = WalletOrder(visible.size, 0, true),
): List<String> {
    val next = order.reordered(visible, from, to)
    val slots = visible.toSet()
    val iterator = next.iterator()
    return accounts.map { if (it in slots) iterator.next() else it }
}


@Composable
internal fun CardDeck(names: List<String>, front: Int, grid: Boolean, select: (String) -> Unit) {
    val s = rz
    val b = bk
    val level = motion
    val scope = rememberCoroutineScope()
    val view = LocalView.current
    val density = LocalDensity.current.density
    val latest by rememberUpdatedState(front)
    val copy = rememberGraphicsLayer()
    DisposableEffect(s, names, grid) {
        onDispose { if (s.removal == null) s.drop = WalletDrop.Idle }
    }
    BoxWithConstraints(Modifier.fillMaxSize().navigationBarsPadding().padding(bottom = 91.dp)) {
        val w = maxWidth.value
        val room = maxHeight.value
        val layout = remember(w, room, names.size) { WalletLayout(w + 2 * Design.inset.value, room, names.size) }
        val maxScroll = layout.maxGridScroll
        var measured by remember(layout, density) { mutableStateOf<Float?>(null) }
        val top = measured ?: 0f
        var scroll by rememberSaveable { mutableFloatStateOf(0f) }
        val scrollState = rememberScrollableState { delta ->
            val old = scroll
            scroll = (scroll - delta / density).coerceIn(0f, maxScroll)
            (old - scroll) * density
        }
        val target = if (grid) 1f else 0f
        val folds = remember(names) { List(min(9, names.size)) { Animatable(target) } }
        LaunchedEffect(grid, level, folds) {
            folds.forEachIndexed { i, animation ->
                if (animation.value != target) launch {
                    if (level.full) delay(walletDelay(min(i, names.lastIndex), names.lastIndex, grid).toLong())
                    animation.animateTo(target, level.spec(Motion.period))
                }
            }
        }
        fun spread(i: Int) = fraction(folds[min(8, i)].value)
        val folding by remember(folds, grid) { derivedStateOf { folds.any { it.value != target } } }
        val nav = WindowInsets.navigationBars.asPaddingValues().calculateBottomPadding().value
        val trayY = room + 91 + nav - max(10f, nav) - 39
        val cardH = w / PassRatio
        val targetScale = (if (grid) layout.mini else layout.span) / w *
            (if (!level.full) 1f else if (grid) 1.045f else 1.018f)
        var position by remember(names, grid) { mutableFloatStateOf(front.toFloat()) }
        var grip by remember { mutableFloatStateOf(0f) }
        var job by remember { mutableStateOf<Job?>(null) }
        var pending by remember(names, grid) { mutableIntStateOf(front) }
        val arrival = s.arrival?.takeIf { it.name in names }
        if (arrival != null) measured?.let { origin ->
            val goal = if (grid) layout.grid(0, 0f) else layout.pose(0, 0f)
            val half = w * goal.scale * .5f
            // The editor scales the presenter. Its final unscaled origin is at the wallet inset.
            val x = layout.width / 2 + goal.dx
            val y = origin + goal.y
            SideEffect {
                arrival.grid = grid
                arrival.destination = Rect(x - half, y - half / PassRatio, x + half, y + half / PassRatio)
            }
        }
        val originDeck = remember(layout, arrival) {
            WalletLayout(w + 2 * Design.inset.value, room, arrival?.old?.size ?: names.size)
        }
        val oldSlots = remember(names, arrival) { names.map { arrival?.old?.indexOf(it) ?: -1 } }
        val removing = s.removal
        val removalDeck = remember(layout, removing) {
            WalletLayout(w + 2 * Design.inset.value, room, removing?.oldNames?.size ?: names.size)
        }
        val removedIndex = remember(names, removing) { removing?.oldNames?.indexOfFirst { it !in names } ?: -1 }
        val removalSlots = remember(names, removing) { names.map { removing?.oldNames?.indexOf(it) ?: -1 } }
        var held by remember(names, grid) { mutableIntStateOf(-1) }
        var order by remember(names, grid) { mutableStateOf(WalletOrder(names.size, front, grid)) }
        var releasing by remember(names, grid) { mutableStateOf(false) }
        var returned by remember(names, grid) { mutableFloatStateOf(0f) }
        val lift by
            animateFloatAsState(
                if (held >= 0) 1f else 0f,
                level.spec(Motion.tap),
                label = "提起卡片",
            )
        val settled by
            remember(names, grid) {
                derivedStateOf { !folding && !grid && s.arrival == null && held < 0 && s.removal == null }
            }
        val hint = rememberSwipeHint(SwipeHint.Card, names.size, !grid && settled)
        var destination by remember(names, grid) { mutableIntStateOf(-1) }
        var shift by remember { mutableStateOf(Offset.Zero) }
        var finger by remember { mutableStateOf(Offset.Zero) }
        var inTrash by remember { mutableStateOf(false) }
        var visited by remember { mutableStateOf(false) }
        var dragPose by remember { mutableStateOf(StackPose()) }
        var clearance by remember { mutableFloatStateOf(0f) }
        var trayArmed by remember { mutableStateOf(false) }
        var anchor by remember { mutableStateOf(Offset.Zero) }
        var sortShift by remember { mutableFloatStateOf(0f) }
        var nextEdge by remember { mutableLongStateOf(0L) }
        var began by remember { mutableStateOf(false) }
        val focus by remember(names, grid, layout) {
            derivedStateOf { if (held >= 0) order.focus(destination, layout.peers) else layout.wrap(layout.anchor(position)) }
        }
        fun lifted(): StackPose {
            val p = dragPose.copy(scale = mix(dragPose.scale, targetScale, lift))
            val matrix = CardProjection(p, cardH)
            val offset = matrix.project(anchor.x, anchor.y)
            return p.copy(
                dx = finger.x - w / 2 - offset.x,
                y = min(trayY - 23 - matrix.lowerEdge(cardH), finger.y - offset.y - clearance * lift),
                alpha = 1f, face = mix(dragPose.face, 1f, lift), lift = lift,
            )
        }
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
                val active=s.arrival
                if (active != null) {
                    active.priorFront = active.old.indexOf(names[latest]).coerceAtLeast(0)
                    active.priorScroll = scroll
                }
                position=added.toFloat()
                pending=added
                scroll=0f
                select(names[added])
                s.newCard=""
                if(active==null)landed()
            } else {
                position=latest.toFloat()
                pending=latest
                if (grid) scroll=layout.revealRow(latest,scroll)
            }
        }
        fun pose(index: Int): StackPose {
            if (arrival != null) {
                val time=arrival.time
                val end=layout.arrivalSeat(index, grid, time)
                if(index==0)return end.copy(alpha=if(time<CardFlight)0f else 1f)
                val old=oldSlots[index]
                if(old<0||time>=CardContact)return end
                val from=if(grid)originDeck.grid(old,arrival.priorScroll)
                    else originDeck.pose(old,arrival.priorFront.toFloat())
                val delay=if(grid).27f+min(index,7)*.028f else .37f+max(0f,4-end.depth)*.035f
                return from.blend(end,phase(time,delay,delay+if(grid).45f else .476f))
            }
            val amount = spread(index)
            val end = if (amount == 1f) layout.grid(index, scroll) else {
                val raw = layout.pose(index, if (held >= 0) focus.toFloat() else position, grip, level.full)
                if (amount == 0f) raw else raw.blend(layout.grid(index, scroll), amount)
            }
            if(removing!=null){
                val old=removalSlots[index]
                if(old>=0){
                    val from=if(grid)removalDeck.grid(old,removing.oldScroll)
                        else removalDeck.pose(old,removing.oldFront.toFloat())
                    val delay = .13f + .024f * min(4, abs(old - removedIndex))
                    return from.blend(end, phase(removing.progress * .9f, delay, delay + .26f))
                }
            }
            return end
        }
        fun hit(p: Offset): Int {
            if (grid) {
                val row = floor((p.y + scroll) / layout.rowHeight).toInt()
                val ix = row * 2 + if (p.x > w / 2) 1 else 0
                if (ix !in names.indices) return -1
                val tile = layout.grid(ix, scroll)
                return if (abs(p.x - w / 2 - tile.dx) <= layout.mini / 2 &&
                    abs(p.y - tile.y) <= layout.mini / (2 * PassRatio)) ix else -1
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
            s.open("accountInfo", names[i], WalletFlight(p, w, top, room, grid, layout.heading, layout.logo))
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
                    select(names[pending])
                }
        }
        fun updateDrag() {
            if (held < 0) return
            val p = lifted()
            val contact = p.touchesTray(w, room, grid, trayY)
            if (!contact) trayArmed = true
            if (!began && abs(shift.x) + abs(shift.y) < 6) return
            began = true
            val hover = trayArmed && contact
            val slot = when {
                hover -> held
                grid -> layout.gridTarget(p.dx + w / 2, p.y + scroll, destination)
                else -> {
                    val travel = if (abs(shift.y) >= abs(shift.x)) -shift.y else shift.x
                    order.target(held, destination, travel + sortShift * layout.band, layout.band, names.lastIndex)
                }
            }
            if (hover && !inTrash || !hover && destination != slot) view.pulse()
            inTrash = hover
            if (hover) visited = true else if (slot != destination) {
                visited = false
                nextEdge = System.nanoTime() + 400_000_000L
            }
            s.drop = if (hover) WalletDrop.Contact else WalletDrop.Ready
            destination = slot
        }
        LaunchedEffect(held, grid, layout, releasing, s.foreground) {
            if (held < 0 || releasing) return@LaunchedEffect
            if (!s.foreground) {
                held = -1
                s.drop = WalletDrop.Idle
                return@LaunchedEffect
            }
            val tilt = WalletTilt(dragPose)
            var last = System.nanoTime()
            var prior = finger
            while (isActive) {
                val now = withFrameNanos { it }
                val dt = max(.001f, (now - last) / 1e9f)
                last = now
                if (level.full) dragPose = tilt.step(dragPose, (finger - prior) / dt, anchor, layout.width, cardH, dt)
                prior = finger
                updateDrag()
                if (!began || inTrash) continue
                if (grid) {
                    val speed = (max(0f, finger.y - room + 34) - max(0f, 50 - finger.y)) * 8
                    scroll = (scroll + speed.coerceIn(-680f, 680f) * min(.1f, dt)).coerceIn(0f, maxScroll)
                } else if (now >= nextEdge) {
                    val direction = foldEdge(finger.x + Design.inset.value, finger.y, layout.width, layout.top, room)
                    val depth = order.rank(destination)
                    if (direction != 0 && depth + direction in names.indices) {
                        // Rebase on the current destination so a long overdrag cannot swallow a step.
                        val travel = if (abs(shift.y) >= abs(shift.x)) -shift.y else shift.x
                        sortShift = depth + direction - order.rank(held) - travel / max(1f, layout.band)
                        updateDrag()
                        nextEdge = now + 320_000_000L
                    }
                }
            }
        }
        fun release(drop: Boolean) {
            val from = held
            if (from !in names.indices || releasing) return
            val account = names[from]
            val remove = drop && inTrash && s.foreground && s.book === b && !s.busy && s.stack.isEmpty()
            val inList = if (grid) finger.y + scroll in -12f..((names.size + 1) / 2 * layout.rowHeight - layout.gap + 12)
                else finger.y in (layout.top - 50)..(room + 31)
            val to = if (drop && began && s.foreground && inList && !visited && destination in names.indices) destination else from
            destination = to
            releasing = true
            inTrash = false
            if(!remove)s.drop=WalletDrop.Idle
            job =
                scope.launch {
                    try {
                        if(remove){
                            val source=lifted()
                            val dust=if(level.full) try {
                                walletDust(copy.toImageBitmap(),w,source.copy(y=source.y+top),names,latest,scroll)
                            } catch(e:CancellationException){throw e} catch(_:Exception){null}
                            else null
                            if(!s.foreground||s.book !== b||s.busy||s.stack.isNotEmpty())return@launch
                            s.change(b.accountName(account),undoable=true,removedCard=account,after={
                                if(s.foreground&&s.tab == RizhangTab.Wallet){
                                    s.removal=dust
                                    s.drop=if(dust==null)WalletDrop.Idle else WalletDrop.Removing
                                    s.sounds.play(3,s.book)
                                    view.pulse(Pulse.Save)
                                }
                            }) { setRemoved(account,true) }
                            while(s.busy)withFrameNanos {}
                            return@launch
                        }
                        val rear = !grid && order.rank(to) > 0 && level.full
                        val spring = Animatable(0f)
                        if (rear) spring.animateTo(SeatCrossing, level.spec(Motion.tap)) { returned = value }
                        spring.animateTo(1f, level.spec(if (rear) Motion.settle else Motion.expand)) { returned = value }
                        returned = 1f
                        if (s.book !== b || s.busy || s.stack.isNotEmpty()) return@launch
                        if (to != from) {
                            val saved = deckOrder(b.accounts, names, from, to, order)
                            // Keep the visible slot, not the name of the card just moved.
                            val newFront = names[order.slot(order.focus(to, layout.peers), to, from)]
                            s.change(
                                "排序已保存",
                                after = {
                                    if (!grid) select(newFront)
                                    landed()
                                },
                            ) {
                                raw.patched("cardOrder" to (saved + removed).array())
                            }
                            // Leave the preview in place until the book has been published.
                            while (s.busy) withFrameNanos {}
                        }
                    } finally {
                        if(s.removal==null)s.drop=WalletDrop.Idle
                        held = -1
                        releasing = false
                        returned = 0f
                    }
                }
        }
        val gesture =
            Modifier.pointerInput(layout, names, grid, level, b, top, s.foreground) {
                try {
                    awaitEachGesture {
                        val down = awaitFirstDown(false)
                        if (releasing || !s.foreground || s.stack.isNotEmpty()) return@awaitEachGesture
                        if (!grid) hint.dismiss()
                        if (folding || s.arrival!=null || s.removal!=null || s.busy) return@awaitEachGesture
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
                                            10.dp.toPx()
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
                            if (!grid && grabbed) {
                                pending = layout.wrap(origin)
                                position = pending.toFloat()
                                select(names[pending])
                            }
                            order = WalletOrder(names.size, layout.wrap(origin), grid)
                            held = source
                            destination = source
                            shift = Offset.Zero
                            finger = p
                            dragPose = pose(source)
                            anchor = dragPose.grab(p.x - w / 2, p.y)
                            clearance = max(0f, p.y - anchor.y * targetScale + cardH * targetScale / 2 - (trayY - 53))
                            trayArmed = !lifted().touchesTray(w, room, grid, trayY)
                            began = false
                            sortShift = 0f
                            nextEdge = System.nanoTime() + 550_000_000L
                            s.banner=null
                            s.drop=WalletDrop.Ready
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
                                val d = (c.position - down.position) / density
                                if (held >= 0) {
                                    finger = c.position / density
                                    shift = d
                                    updateDrag()
                                } else if (!grid && c.pressed) {
                                    position = layout.drag(start, if (axis == 1) d.x else d.y)
                                }
                                if (!c.pressed) break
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
                    if(s.removal==null)s.drop=WalletDrop.Idle
                    held = -1
                }
            }
        val sourcePage = s.navigation.layers.firstOrNull { it.item is WalletFlight && !it.horizontal }
        val center = focus
        val viewportCenter = view.height / density / 2 - top
        val visible by
            remember(layout, grid, names, center) {
                derivedStateOf {
                    buildSet {
                        for (i in -layout.peers - 1..1) add(layout.wrap(center + i))
                        if (held >= 0 && !grid) {
                            for (depth in 0..layout.peers) add(order.slot(layout.wrap(focus - depth), destination, held))
                        }
                        if (folding || grid) {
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
                .onGloballyPositioned { coordinates ->
                    if (coordinates.size.width > 0 && coordinates.size.height > 0) {
                        // positionInRoot includes the temporary sheet retreat. Undo it for the landing.
                        val origin = coordinates.positionInRoot().y
                        val height = coordinates.size.height.toFloat()
                        val scale = (coordinates.localToRoot(Offset(0f, height)).y - origin) / height
                        measured = (origin / scale.coerceAtLeast(.1f)).roundToInt() / density
                    }
                }
                .then(
                    if (grid) Modifier.scrollable(scrollState, Orientation.Vertical) else Modifier
                )
                .then(gesture)
                // Clip the actual layer, not just the pixels. Off-screen rows
                // must not obscure the account toolbar in the accessibility tree.
                .graphicsLayer { clip = held < 0 && (grid || folding) }
        ) {
            for (i in visible) key(names[i]) {
                val name = names[i]
                val turn = sourcePage?.takeIf { level.full && it.key == name }
                val dragging = held == i
                val slot = if (held < 0) i else order.slot(i, held, destination)
                // A neighbour can move by one seat only. Keep its path stable
                // when the finger reverses across the same boundary.
                val neighbour =
                    if (held < 0 || dragging) i
                    else {
                        val rank = order.rank(i)
                        order.index(if (rank < order.rank(held)) rank + 1 else rank - 1)
                    }
                val moved by
                    key(names, grid, held) {
                        animateFloatAsState(
                            if (!dragging && slot != i) 1f else 0f,
                            level.spec(Motion.tap),
                            label = "卡片让位",
                        )
                    }
                val reveal = remember(layout, grid, held, i) {
                    if (dragging && !grid && order.rank(i) > 0) {
                        val depth = order.rank(i)
                        layout.foldBoundary(depth, -w / 2) to layout.foldBoundary(depth, w / 2)
                    } else null
                }
                val frame =
                    remember(layout, grid, names, slot, dragging, level, neighbour, held, arrival, removing) {
                        derivedStateOf {
                            val v = pose(i)
                            if (!dragging) {
                                if (i == neighbour) v else v.blend(pose(neighbour), moved)
                            } else {
                                val raised=lifted()
                                if (releasing && !grid && level.full && order.rank(slot) > 0)
                                    return@derivedStateOf layout.placeBehind(raised, pose(slot), returned)
                                val seat = phase(returned, 0f, .82f)
                                val bounce =
                                    if (level.full)
                                        sin(PI.toFloat() * phase(returned, .65f, 1f)) * 2.8f
                                    else 0f
                                val landing = raised.blend(pose(slot), seat)
                                landing.copy(y = landing.y + bounce)
                            }
                        }
                    }
                val shown by remember(frame) { derivedStateOf { frame.value.alpha > 0f } }
                if (shown) {
                    val rank = layout.wrap(center - slot)
                    val restingZ = if (rank == 0) 10f else 5f - rank
                    val rear = dragging && !grid && rank > 0
                    val behind by remember(names, grid) {
                        derivedStateOf { releasing && (!level.full || returned >= SeatCrossing) }
                    }
                    val z = if (dragging && !(rear && behind)) 20f else restingZ
                    val exposed =
                        held >= 0 &&
                            !grid &&
                            !dragging &&
                            order.rank(destination) == 0 &&
                            rank == 1 &&
                            !releasing
                    Box(
                        Modifier.align(Alignment.TopCenter)
                            .zIndex(z)
                            .wrapContentSize(Alignment.TopCenter, unbounded = true)
                            .width(w.dp)
                            .aspectRatio(PassRatio)
                            .drawWithContent {
                                // Only the lifted card can leave the grid to touch the tray.
                                if (grid && held >= 0 && !dragging) {
                                    val margin = (w.dp.toPx() - size.width) / 2
                                    clipRect(-margin, 0f, size.width + margin, room.dp.toPx()) {
                                        this@drawWithContent.drawContent()
                                    }
                                } else drawContent()
                            }
                            .graphicsLayer {
                                val p =
                                    if (turn == null) frame.value
                                    else (turn.item as WalletFlight).inDeck(turn, density)
                                applyPose(p)
                                if (sourcePage != null && turn == null && level.full) {
                                    val retreat = walletRetreat(sourcePage.progress)
                                    translationX *= retreat
                                    translationY += ((p.y - viewportCenter) * (retreat - 1)).dp.toPx()
                                    scaleX *= retreat
                                    scaleY *= retreat
                                }
                                if (i == front) {
                                    val direction = if (names.size == 2 && front == 1) 1 else -1
                                    translationX += direction * hint.nudge * 9.dp.toPx()
                                }
                                passShadow(p)
                                clip = true
                            }
                            .drawWithCache {
                                val cut = Path()
                                onDrawWithContent {
                                    if (reveal == null || lift >= 1f || releasing || !level.full) drawContent()
                                    else {
                                        cut.reset()
                                        cut.moveTo(0f, 0f)
                                        cut.lineTo(size.width, 0f)
                                        cut.lineTo(size.width, mix(reveal.second.dp.toPx(), size.height, lift))
                                        cut.lineTo(0f, mix(reveal.first.dp.toPx(), size.height, lift))
                                        cut.close()
                                        clipPath(cut) { this@onDrawWithContent.drawContent() }
                                    }
                                }
                            }
                            .drawWithContent {
                                if(dragging) {
                                    copy.record { this@drawWithContent.drawContent() }
                                    drawLayer(copy)
                                } else drawContent()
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
                            face = {
                                when {
                                    exposed -> 1f
                                    turn != null -> (turn.item as WalletFlight).inDeck(turn, density).face
                                    else -> frame.value.face
                                }
                            },
                            outerShadow = true,
                            heading = layout.heading,
                            logoSide = layout.logo,
                            miniWidth = if (grid || folding) layout.mini else 0f,
                            miniAlpha = { spread(i) },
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
        }
    }
}
