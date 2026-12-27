package app.shizhang.pocketledger

import androidx.compose.ui.geometry.Offset
import kotlin.math.*

internal data class ChartMotion(val position: Float, val velocity: Float = 0f) {
    fun advance(goal: Float, dt: Float): ChartMotion {
        if (goal == position) return ChartMotion(goal)
        val speed = if (goal == 1f) 1.9f else -1.9f
        val ramp = min(dt, abs(speed - velocity) / 76)
        val next = velocity + (speed - velocity).coerceIn(-76 * dt, 76 * dt)
        val p = position + (velocity + next) * .5f * ramp + next * (dt - ramp)
        return if (p <= 0 || p >= 1) ChartMotion(fraction(p)) else ChartMotion(p, next)
    }
}

internal class BarScale(val w: Float, val h: Float, val n: Int, low: Long, high: Long) {
    val pitch = w / n
    val width = if (n == 6) min(34f, pitch * .54f) else min(22f, pitch * .61f)
    val unit = h / max(1f, high.toFloat() - low)
    val zero =
        when {
            low >= 0 -> h
            high <= 0 -> 0f
            else -> min(h - 6, max(6f, high * unit))
        }

    fun bar(index: Int, value: Long): Bar {
        val length =
            if (value == 0L) 3f
            else min(if (value < 0) h - zero else zero, max(5f, abs(value * unit)))
        val y =
            when {
                value == 0L -> max(0f, min(h - 3, zero - 1.5f))
                value < 0 -> zero
                else -> zero - length
            }
        return Bar((index + .5f) * pitch, 64 + y, width, length)
    }
}

internal data class Bar(val x: Float, val y: Float, val width: Float, val height: Float)

internal class Ribbon(w: Float, h: Float, bar: Bar, t: Float) {
    private val scale = h / 280
    private val circle = 2 * PI.toFloat()
    private val bend = circle * (1 - t)
    private val mid = PI.toFloat() * (1 + .5f * t * (2 - t))
    private val length = mix(102 * scale * circle, bar.height, t + .46f * t * (1 - t))
    val edge = mix(22 * scale, bar.width * .5f, t)
    private val r = if (bend < 1e-4f) 0f else length / bend
    private var fit = 1f
    private var x = 0f
    private var y = 0f
    val left: Float
    val right: Float

    fun point(u: Float, v: Float): Offset {
        if (r == 0f) return Offset(x - v, y + (.5f - u) * length)
        val a = mid + (u - .5f) * bend
        return Offset(x + fit * (r + v) * sin(a), y - fit * (r + v) * cos(a))
    }

    fun seam(span: Float) = phase(span * fit * (length - edge * bend), 1.5f, 6f)

    init {
        val center = bar.y + bar.height / 2
        if (r == 0f) {
            x = bar.x
            y = center
            left = x - edge
            right = x + edge
        } else if (t == 0f) {
            x = w / 2
            y = h / 2
            left = x - 124 * scale
            right = x + 124 * scale
        } else {
            var x1 = Float.MAX_VALUE
            var x2 = -x1
            var y1 = Float.MAX_VALUE
            var y2 = -y1
            for (i in -1..5) {
                val u =
                    when (i) {
                        -1 -> 0f
                        5 -> 1f
                        else -> .5f + (i * circle * .25f - mid) / bend
                    }
                if (u !in 0f..1f) continue
                for (j in listOf(-1, 1)) {
                    val p = point(u, j * edge)
                    x1 = min(x1, p.x)
                    x2 = max(x2, p.x)
                    y1 = min(y1, p.y)
                    y2 = max(y2, p.y)
                }
            }
            fit =
                min(
                    1f,
                    min((w - 20 * scale) / max(.0001f, x2 - x1), 260 * scale / max(.0001f, y2 - y1)),
                )
            val pad = (4 + 6 * (1 - t)) * scale
            val dx = (x2 - x1) * fit * .5f + pad
            val dy = (y2 - y1) * fit * .5f + pad
            val cx = min(w - dx, max(dx, mix(w / 2, bar.x, t)))
            x = cx - (x1 + x2) * fit * .5f
            y = min(h - dy, max(dy, mix(h / 2, center, t))) - (y1 + y2) * fit * .5f
            left = cx - (x2 - x1) * fit * .5f
            right = cx + (x2 - x1) * fit * .5f
        }
    }
}
