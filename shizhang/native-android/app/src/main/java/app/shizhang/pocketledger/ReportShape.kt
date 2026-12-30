package app.shizhang.pocketledger

import kotlin.math.*

internal const val CIRCLE = 2 * PI
internal const val PLOT_TOP = 64.0
internal const val PLOT_BOTTOM = 40.0
internal fun interpolate(a: Double, b: Double, t: Double) = a + (b - a) * t
internal fun phase(t: Double, start: Double, end: Double): Double {
    val p = ((t - start) / (end - start)).coerceIn(0.0, 1.0)
    return p * p * (3 - 2 * p)
}

internal fun focusEase(p: Double): Double {
    val k = 1 - p
    return 1 - k * k * k * (1 + 1.95 * p)
}

// Integrate the acceleration ramp and the remaining constant-speed interval separately.
internal class ChartMotion(var position: Double, var velocity: Double = 0.0) {
    fun advance(goal: Double, dt: Double) {
        if (goal == position) { velocity = 0.0; return }
        if (dt <= 0) return
        val speed = if (goal == 1.0) 1.9 else -1.9
        val ramp = min(dt, abs(speed - velocity) / 76)
        val next = velocity + (speed - velocity).coerceIn(-76 * dt, 76 * dt)
        val p = position + (velocity + next) * .5 * ramp + next * (dt - ramp)
        position = p.coerceIn(0.0, 1.0)
        velocity = if (p <= 0 || p >= 1) 0.0 else next
    }
}

internal class BarScale(w: Double, val h: Double, val n: Int, low: Long, high: Long) {
    val pitch = w / n
    val width = if (n == 6) min(34.0, pitch * .54) else min(22.0, pitch * .61)
    val unit = h / max(1.0, high.toDouble() - low)
    val zero = when {
        low >= 0 -> h
        high <= 0 -> 0.0
        else -> min(h - 6, max(6.0, high * unit))
    }
    fun bar(index: Int, value: Long): Bar {
        val length = if (value == 0L) 3.0
            else min(if (value < 0) h - zero else zero, max(5.0, abs(value * unit)))
        val y = when {
            value == 0L -> max(0.0, min(h - 3, zero - 1.5))
            value < 0 -> zero
            else -> zero - length
        }
        return Bar((index + .5) * pitch, PLOT_TOP + y, width, length)
    }
}

internal class Bar(val x: Double, var y: Double, val width: Double, var height: Double) {
    var rise = 0.0
    var visible = 0.0
}

// Reused for every frame. Keep double precision through the near-flat projection
// where the centre of the arc can be far outside the view.
internal class Ribbon {
    var bend = 0.0
    var mid = 0.0
    var length = 0.0
    var edge = 0.0
    var radius = 0.0
    var fit = 1.0
    var x = 0.0
    var y = 0.0
    var progress = 0.0
    var left = 0.0
    var right = 0.0

    fun angle(u: Double) = mid + (u - .5) * bend
    fun px(u: Double, v: Double) =
        if (radius == 0.0) x - v else x + fit * (radius + v) * sin(angle(u))
    fun py(u: Double, v: Double) =
        if (radius == 0.0) y + (.5 - u) * length else y - fit * (radius + v) * cos(angle(u))
    fun seam(span: Double) = phase(span * fit * (length - edge * bend), 1.5, 6.0)

    fun flat(cx: Double, cy: Double, width: Double, height: Double) {
        bend = 0.0; mid = 0.0; radius = 0.0; fit = 1.0; progress = 1.0
        x = cx; y = cy; length = height; edge = width * .5
        left = x - edge; right = x + edge
    }

    fun project(w: Double, h: Double, bar: Bar, t: Double) {
        val cy = bar.y + bar.height / 2
        if (t >= 1 - 1e-6) return flat(bar.x, cy, bar.width, bar.height)
        val scale = h / 280
        progress = t
        bend = CIRCLE * (1 - t)
        mid = PI * (1 + .5 * t * (2 - t))
        length = interpolate(102 * scale * CIRCLE, bar.height, t + .46 * t * (1 - t))
        edge = interpolate(22 * scale, bar.width * .5, t)
        radius = length / bend
        fit = 1.0
        if (t <= 0) {
            x = w / 2; y = h / 2
            left = x - 124 * scale; right = x + 124 * scale
            return
        }
        x = 0.0; y = 0.0
        var x1 = 1e15
        var x2 = -x1
        var y1 = x1
        var y2 = x2
        for (i in -1..5) {
            val u = when (i) {
                -1 -> 0.0
                5 -> 1.0
                else -> .5 + (i * CIRCLE * .25 - mid) / bend
            }
            if (u < 0 || u > 1) continue
            for (j in -1..1 step 2) {
                val a = px(u, j * edge)
                val b = py(u, j * edge)
                x1 = min(x1, a); x2 = max(x2, a)
                y1 = min(y1, b); y2 = max(y2, b)
            }
        }
        fit = min(1.0, min((w - 20 * scale) / (x2 - x1), 260 * scale / (y2 - y1)))
        val pad = (4 + 6 * (1 - t)) * scale
        val dx = (x2 - x1) * fit * .5 + pad
        val dy = (y2 - y1) * fit * .5 + pad
        val center = min(w - dx, max(dx, interpolate(w / 2, bar.x, t)))
        x = center - (x1 + x2) * fit * .5
        y = min(h - dy, max(dy, interpolate(h / 2, cy, t))) - (y1 + y2) * fit * .5
        left = center - (x2 - x1) * fit * .5
        right = center + (x2 - x1) * fit * .5
    }

    fun columnRise(t: Double, gap: Int, count: Int, empty: Boolean, bar: Bar): Double {
        val distance = abs(gap) * 5.0 / (count - 1)
        if (empty) return phase(t, .24 + .022 * distance, .79 + .02 * distance)
        if (gap == 0) return 1.0
        val space = max(left - bar.x, bar.x - right) - bar.width * .5
        val clearance = phase(space, bar.width * .035, bar.width * .32)
        return clearance * phase(t, .65 - .041 * (distance - 1), .94 - .018 * (distance - 1))
    }
}

internal class Sector {
    var u = 0.0
    var v = 0.0
    var outer = 0.0
    var inner = 0.0
    var outRate = 0.0
    var inRate = 0.0
    var a = 0.0
    var b = 0.0
    var seam = 0.0

    fun set(s: Ribbon, from: Double, to: Double, expansion: Double, scale: Double) {
        val t = s.progress
        val lift = 6.8 * scale * expansion * (1 - t)
        outer = s.edge + lift
        inner = -s.edge - lift * .18
        seam = s.seam(to - from)
        val gap = min(.016 / CIRCLE * (1 - t), .15 * (to - from)) * seam
        u = from + gap
        v = to - gap
        outRate = s.length + outer * s.bend
        inRate = s.length + inner * s.bend
        val limit = min((v - u) * inRate / 2.5, s.edge)
        a = min(limit, interpolate(6 * scale, if (from < .000001) 4.0 else 0.0, t))
        b = min(limit, interpolate(6 * scale, if (to > .999999) 9.0 else 0.0, t))
    }
}
