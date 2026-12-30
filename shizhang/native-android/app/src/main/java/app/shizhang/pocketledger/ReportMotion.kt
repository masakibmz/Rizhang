package app.shizhang.pocketledger

import androidx.compose.runtime.*
import kotlin.math.*

internal class Channel {
    var value = 0.0
        private set
    private var start = 0.0
    var target = 0.0
        private set
    fun aim(next: Double) {
        start = value
        target = next
    }
    fun paint(f: Double) {
        value = if (f == 1.0) target else interpolate(start, target, f)
    }
}

internal class Slice(group: GroupSum) {
    val key = group.name
    val order = group.order
    val color = group.color
    val weight = Channel()
    val lift = Channel()
    val opacity = Channel()
    var column = 0.0
    var from = 0.0
    var to = 0.0

    fun aim(share: Double, selected: String) {
        weight.aim(share)
        lift.aim(if (share > 0 && selected == key) 1.0 else 0.0)
        opacity.aim(when {
            share <= 0 -> 0.0
            selected.isEmpty() || selected == key -> 1.0
            share < .02 -> .60
            else -> .38
        })
    }
    fun paint(f: Double) {
        weight.paint(f)
        lift.paint(f)
        opacity.paint(f)
    }
}

internal class ReportTarget(
    val summary: ReportData, val columns: List<ReportBar>, val cursor: Int, val focus: String,
    val budget: Long, val hidden: Boolean,
) {
    val group = summary.groups[focus]
    val amount = if (focus.isEmpty()) summary.net else group?.cents ?: 0L
    val count = if (focus.isEmpty()) summary.included.size else group?.bills?.size ?: 0
    val amounts = with(summary.totals) {
        longArrayOf(amount, expense, income, net, abs(this@ReportTarget.budget - budget))
    }
    fun scale(w: Double, h: Double) = BarScale(w, h - PLOT_TOP - PLOT_BOTTOM, columns.size,
        min(0L, columns.minOf { it.amount }), max(0L, columns.maxOf { it.amount }))
}

// A single frame clock drives both the graph and its summary. The draw pass
// reads revision, so a morph doesn't recompose the report or its record list.
internal class ReportMotion(val w: Double, val h: Double, initial: ReportTarget, bars: Boolean) {
    var target = initial
        private set
    val clock = ChartMotion(if (bars) 1.0 else 0.0)
    val band = Ribbon()
    val zero = Channel()
    var pieces = emptyList<Slice>()
        private set
    private val amounts = LongArray(5)
    private val starts = LongArray(5)
    private val n = initial.columns.size
    private val ys = Array(n) { Channel() }
    private val heights = Array(n) { Channel() }
    val frames = initial.scale(w, h).let { scale -> Array(n) { scale.bar(it, 0) } }
    var revision by mutableIntStateOf(0)
        private set
    var dial = 0.0
    var icons = 0.0
    var guides = 0.0
    var title = 0.0
    var goal = clock.position
        private set
    private var last = 0L
    private var began = 0L
    private var duration = 0L
    val switching get() = goal != clock.position
    val running get() = switching || duration > 0
    val empty get() = target.summary.ring.isEmpty()
    val destination get() = target.columns[target.cursor]

    init {
        retarget(initial, 0)
        paint(1.0)
    }

    private fun updatePieces() {
        val data = target.summary
        val next = pieces.associateByTo(mutableMapOf()) { it.key }
        for (g in data.ring) next.getOrPut(g.name) { Slice(g) }
        for (g in destination.keys) next.getOrPut(g.name) { Slice(g) }
        pieces = next.values.sortedWith(compareBy<Slice> { it.order }.thenBy { it.key })
        for (p in pieces) {
            val share = max(0L, data.groups[p.key]?.cents ?: 0L) / data.total
            p.aim(share, target.focus)
            p.column = destination.share(p.key)
        }
    }

    private fun retarget(to: ReportTarget, ms: Int) {
        target = to
        updatePieces()
        val scale = to.scale(w, h)
        zero.aim(scale.zero)
        for (i in frames.indices) {
            val bar = scale.bar(i, to.columns[i].amount)
            ys[i].aim(bar.y)
            heights[i].aim(bar.height)
        }
        amounts.copyInto(starts)
        duration = ms * 1_000_000L
    }

    fun redirect(to: ReportTarget, bars: Boolean, animate: Boolean, now: Long) {
        val next = if (bars) 1.0 else 0.0
        // Only chart reversal integrates the remaining interval. A new focus
        // always starts at the last rendered values, even between vsyncs.
        if (switching) tick(now)
        if (target !== to) {
            if (target.summary === to.summary && target.columns === to.columns &&
                target.focus == to.focus && target.hidden == to.hidden && target.budget == to.budget) {
                // Annual bar pans only change the cursor. Leave the focus clock alone.
                target = to
                if (!bars || switching) updateDestination()
            } else {
                val ms = if (target.summary === to.summary && target.focus != to.focus)
                    Motion.focus else Motion.period
                retarget(to, if (target.hidden != to.hidden) 0 else ms)
                began = now
            }
        }
        if (goal != next) {
            goal = next
            updateDestination()
            if (!switching) clock.velocity = 0.0
        }
        last = now
        if (!animate) {
            clock.position = goal
            clock.velocity = 0.0
            duration = 0
        }
        tick(now)
    }

    // Rebind the monthly partition without changing a partially completed lift.
    private fun updateDestination() {
        val next = pieces.toMutableList()
        for (g in destination.keys) if (next.none { it.key == g.name }) next.add(Slice(g))
        next.sortWith(compareBy<Slice> { it.order }.thenBy { it.key })
        for (p in next) p.column = destination.share(p.key)
        pieces = next
    }

    fun tick(now: Long) {
        if (switching) clock.advance(goal, (now - last) / 1e9)
        last = max(last, now)
        val progress = if (duration == 0L) 1.0 else ((now - began).toDouble() / duration).coerceIn(0.0, 1.0)
        paint(focusEase(progress))
        if (progress >= 1) duration = 0
    }

    private fun paint(f: Double) {
        for (i in pieces.indices) pieces[i].paint(f)
        if (f == 1.0) {
            for (i in pieces.indices) {
                val p = pieces[i]
                if (p.weight.target <= 0 && p.column <= 0) {
                    pieces = pieces.filter { it.weight.target > 0 || it.column > 0 }
                    break
                }
            }
        }
        zero.paint(f)
        for (i in frames.indices) {
            ys[i].paint(f)
            heights[i].paint(f)
            frames[i].y = ys[i].value
            frames[i].height = heights[i].value
        }
        for (i in amounts.indices) {
            val end = target.amounts[i]
            amounts[i] = when {
                target.hidden -> 0L
                f >= 1 -> end
                f <= 0 -> starts[i]
                else -> {
                    val v = interpolate(starts[i].toDouble(), end.toDouble(), f)
                    if (v < 0) -(-v).roundToLong() else v.roundToLong()
                }
            }
        }
        layout()
        revision++
    }

    fun amount(index: Int): Long {
        revision
        return amounts[index]
    }

    private fun layout() {
        val t = clock.position
        val cursor = target.cursor
        val u = phase(t, .015, .79)
        dial = 1 - phase(t, 0.0, if (empty) .52 else .255)
        icons = 1 - phase(t, 0.0, .145)
        guides = phase(t, if (empty) .22 else .45, if (empty) .62 else .82)
        title = phase(t, if (empty) .45 else .68, .92)
        val labels = phase(t, if (empty) .72 else .79, 1.0)
        band.project(w, h, frames[cursor], u)
        for (i in frames.indices) {
            val frame = frames[i]
            frame.rise = band.columnRise(t, i - cursor, n, empty, frame)
            frame.visible = labels * phase(frame.rise, .55, 1.0)
        }
        val blend = if (!empty && destination.keys.isNotEmpty()) phase(u, .12, .98) else 0.0
        var sum = 0.0
        for (i in pieces.indices) sum += pieces[i].weight.value
        var pos = 0.0
        for (i in pieces.indices) {
            val p = pieces[i]
            p.from = pos
            pos += interpolate(if (sum > 0) p.weight.value / sum else 0.0, p.column, blend)
            p.to = pos
        }
    }

    fun sectorAt(x: Double, y: Double, inner: Double): String? {
        val dx = x - w / 2
        val dy = y - h / 2
        val r = (dx * dx + dy * dy) * 280 * 280 / (h * h)
        if (r < inner * inner || r > 140 * 140) return null
        var f = atan2(dx, -dy) / CIRCLE
        if (f < 0) f += 1
        for (p in pieces) if (f >= p.from && f < p.to && p.weight.target > 0) return p.key
        return null
    }

    fun column(x: Double) = floor(x * n / max(1.0, w)).toInt().coerceIn(0, n - 1)
    fun barPartAt(x: Double, y: Double): String? {
        val j = column(x)
        val rect = frames[j]
        if (abs(x - rect.x) > rect.width * .5) return null
        val u = (rect.y + rect.height - y) / max(1.0, rect.height)
        if (u < 0 || u > 1) return null
        val bar = target.columns[j]
        var pos = 0.0
        for (i in bar.keys.indices) {
            pos += bar.shares[i]
            if (u <= pos) return bar.keys[i].name
        }
        return null
    }
}
