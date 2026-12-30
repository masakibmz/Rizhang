package app.shizhang.pocketledger

import androidx.activity.compose.PredictiveBackHandler
import androidx.compose.foundation.gestures.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.input.pointer.*
import androidx.compose.ui.input.pointer.util.VelocityTracker
import androidx.compose.ui.unit.dp
import kotlin.math.*

internal fun backIntent(vx: Float, vy: Float, reserved: Boolean = false, edge: Boolean = false) =
    vx > 1.35f * abs(vy) && (!reserved || edge)

internal fun shouldDismiss(progress: Float, velocity: Float, length: Float, side: Boolean): Boolean {
    val distance = (1 - progress) * length
    if (side) return velocity > -360f &&
        (distance > max(64f, length * .22f) || distance > 18f && velocity > 680f)
    return velocity >= -360f && (progress < .62f || distance > 20f && velocity > 630f)
}

internal data class PageGlide(val seconds: Float, val slope: Float) {
    fun speed(t: Float, travel: Float): Float {
        val u = 1 - fraction(t)
        return travel * u * (slope + 3 * (2 - slope) * fraction(t)) / seconds
    }
}

// PageMotion.h uses normalized widths per second for side returns.
internal fun pageGlide(travel: Float, along: Float): PageGlide {
    var seconds = .135f + .18f * fraction(travel)
    if (along > 1f) seconds = min(seconds, max(.11f, 2.7f * travel / along))
    return PageGlide(seconds, (max(0f, along) * seconds / max(.001f, travel)).coerceAtMost(3f))
}

internal fun Route.beginTracking(side: Boolean) {
    revision++
    tracking = true
    reversible = true
    if (item is RecordSource && progress >= 1f) recordReturning = true
    horizontal = side
    closing = false
}

internal fun Route.endTracking() {
    tracking = false
    revision++
}

internal fun Route.restoreFrame() {
    progress = if (closing) 0f else 1f
    tracking = false
    reversible = false
    horizontal = false
    recordReturning = false
    releaseSpeed = 0f
}

internal fun Route.release(speed: Float, length: Float, density: Float): Boolean {
    releaseSpeed = speed / length.coerceAtLeast(1f)
    val velocity = speed / density
    if (item is RecordSource && horizontal)
        return pageIntent((1 - progress) * length / density, velocity, length / density) != 0
    return if (item is WalletFlight && !horizontal)
        velocity >= -390 && (progress < .68f || progress < .95f && velocity > 560)
    else shouldDismiss(progress, velocity, length / density, horizontal)
}

@Composable
internal fun DriveSheet(s: RzState, page: Route, level: Movement) {
    val revision = page.revision
    LaunchedEffect(page.closing, page.tracking, revision, level) {
        if (page.tracking) return@LaunchedEffect
        val from = page.progress
        val end = if (page.closing) 0f else 1f
        val travel = abs(end - from)
        val speed = page.releaseSpeed * (if (page.closing) 1 else -1)
        val glide = pageGlide(travel, speed)
        val seconds = when {
            page.horizontal || page.recordReturning -> glide.seconds
            page.deletedBill != null -> .20f
            s.arrival?.page === page && page.closing -> CardFlight * .52f
            page.item is WalletFlight -> max(.105f, travel * if (page.closing) .59f else .72f)
            page.name == "detail" -> max(.155f, travel * if (page.closing) .42f else .5f)
            else -> glide.seconds
        }
        fun valid() = revision == page.revision && !page.tracking && page.closing == (end == 0f)
        if (travel >= .001f)
            frames(level.ms((seconds * 1000).roundToInt())) { t ->
                if (!valid()) return@frames
                val f = when {
                    page.horizontal || page.recordReturning -> glideAt(t, glide.slope)
                    page.item is WalletFlight -> t
                    page.name == "detail" -> 1 - (1 - t).pow(3) * (1 + 2.15f * t)
                    else -> glideAt(t, glide.slope)
                }
                page.releaseSpeed = when {
                    !page.horizontal && page.item is WalletFlight -> (from - end) / seconds
                    !page.horizontal && !page.recordReturning && page.name == "detail" ->
                        (from - end) * (1 - t).pow(2) * (.85f + 8.6f * t) / seconds
                    else -> glide.speed(t, from - end)
                }
                page.progress = mix(from, end, f)
            }
        if (!valid()) return@LaunchedEffect
        page.restoreFrame()
        if (page.closing) s.navigation.finish(page)
    }
    DisposableEffect(page) { onDispose { page.tracking = false } }
}

@Composable
internal fun SystemReturn(s: RzState) {
    val top = s.navigation.top
    LaunchedEffect(s.foreground) {
        if (!s.foreground && top?.horizontal == true && !top.closing) {
            top.revision++
            top.restoreFrame()
        }
    }
    PredictiveBackHandler(enabled = s.busy || top != null || s.tab != RizhangTab.Ledger || s.calendar) { events ->
        val page = s.navigation.top
        var owned = false
        var committed = false
        val blocked = s.busy || page?.tracking == true || page?.closing == true
        val start = page?.progress ?: 1f
        try {
            events.collect { event ->
                if (!blocked && page != null && s.foreground && s.navigation.top === page && !s.busy) {
                    if (!owned) {
                        page.beginTracking(true)
                        owned = true
                    }
                    page.progress = start * (1f - fraction(event.progress))
                }
            }
            if (!blocked && !s.busy && s.foreground && page === s.navigation.top) {
                committed = true
                when {
                    page != null -> s.pop()
                    s.tab != RizhangTab.Ledger -> s.selectTab(RizhangTab.Ledger)
                    else -> s.calendar = false
                }
            }
        } finally {
            if (owned && page != null) {
                if (!committed) page.releaseSpeed = 0f
                page.endTracking()
            }
        }
    }
}

// A child can exclude its entire touch sequence without consuming its own taps.
internal val LocalReturnPage = compositionLocalOf<Route?> { null }

@Composable
internal fun Modifier.reserveReturn(edgeAllowed: Boolean = false): Modifier {
    val page = LocalReturnPage.current ?: return this
    return pointerInput(page, edgeAllowed) {
        awaitEachGesture {
            val down = awaitFirstDown(false, PointerEventPass.Initial)
            page.excludedAt = down.uptimeMillis
            page.edgeAllowed = edgeAllowed
        }
    }
}

internal fun Modifier.returnGesture(page: Route, s: RzState, level: Movement) =
    pointerInput(page, level, s.foreground) {
        awaitEachGesture {
            val start = awaitFirstDown(false)
            if (s.navigation.top !== page || page.closing || page.zoomed || page.tracking || s.busy)
                return@awaitEachGesture
            val edge = start.position.x < 26.dp.toPx()
            val reserved = page.excludedAt == start.uptimeMillis
            val wallet = page.item as? WalletFlight
            if (reserved && !page.edgeAllowed || page.pushed && !edge && wallet == null) return@awaitEachGesture
            val velocity = VelocityTracker()
            velocity.addPosition(start.uptimeMillis, start.position)
            var engaged = false
            var initial = 1f
            var length = 1f
            try {
                while (true) {
                    val event = awaitPointerEvent(if (edge || wallet != null && wallet.scroll.value == 0) PointerEventPass.Initial else PointerEventPass.Main)
                    val point = event.changes.singleOrNull { it.id == start.id } ?: break
                    if (event.changes.size != 1 || page.closing || s.busy || s.navigation.top !== page) break
                    velocity.addPosition(point.uptimeMillis, point.position)
                    val delta = point.position - start.position
                    if (!engaged) {
                        if (!point.pressed || point.isConsumed || page.tracking) break
                        if (page.item is CategoryPick && page.item.parent.isNotBlank() &&
                            start.position.y < 65.dp.toPx() && abs(delta.y) > 32.dp.toPx() &&
                            (delta.y < 0) != page.expanded) {
                            point.consume()
                            page.expanded = delta.y < 0f
                            break
                        }
                        if (delta.getDistance() < viewConfiguration.touchSlop) continue
                        val v = velocity.calculateVelocity()
                        val side = if (v.x == 0f && v.y == 0f)
                            backIntent(delta.x, delta.y, reserved, edge)
                        else backIntent(v.x, v.y, reserved, edge)
                        if (side && page.pushed && !edge) break
                        if (!side && (page.pushed && wallet == null || reserved || delta.y <= abs(delta.x))) break
                        if (!side && wallet != null && wallet.scroll.value > 0) break
                        if (page.progress < 1f && page.horizontal != side) break
                        initial = page.progress
                        length = (if (side) size.width else size.height).coerceAtLeast(1).toFloat()
                        if (page.item is WalletFlight && !side) length = min(310.dp.toPx(), size.width * .70f)
                        page.beginTracking(side)
                        engaged = true
                    }
                    point.consume()
                    page.progress = fraction(initial - (if (page.horizontal) delta.x else delta.y) / length)
                    if (!point.pressed) {
                        val v = velocity.calculateVelocity()
                        if (page.release(if (page.horizontal) v.x else v.y, length, density)) s.pop()
                        break
                    }
                }
            } finally {
                if (engaged) page.endTracking()
            }
        }
    }
