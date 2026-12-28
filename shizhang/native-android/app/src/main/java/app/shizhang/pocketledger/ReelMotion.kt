package app.shizhang.pocketledger

import kotlin.math.*

internal class ReelDrag(val step: Float, count: Int, initial: Float, val elastic: Boolean) {
    val limit = step * max(0, count - 1)
    var offset = initial
    private var velocity = 0f
    private var lastTime = 0L

    fun move(d: Float, time: Long): Float {
        if (limit == 0f || d == 0f) return offset
        val dt = max(.004f, (time - lastTime) / 1000f)
        val v = (d / dt).coerceIn(-9000f, 9000f)
        if (lastTime == 0L || dt > .07f || v * velocity < 0 && abs(d) >= 3f) velocity = v
        else {
            val factor = if (dt < .025f && abs(d) < 1.5f) .24f else 1f
            velocity += (v - velocity) * dt / (dt + .014f) * factor
        }
        lastTime = time
        val edge = offset - offset.coerceIn(0f, limit)
        var raw = offset + d
        if (edge * d < 0 && abs(d) <= abs(edge)) {
            offset = raw
            return offset
        }
        if (edge * d > 0) raw += edge * abs(edge) / max(.001f, 12 - abs(edge))
        val bounded = raw.coerceIn(0f, limit)
        val extra = raw - bounded
        offset = bounded + if (elastic) extra * 12 / (12 + abs(extra)) else 0f
        return offset
    }

    fun release(time: Long): Float =
        if (offset !in 0f..limit) 0f else velocity * fraction((80 - (time - lastTime)) / 54f)

    fun target(speed: Float): Int {
        val horizon = .115f + .09f * min(1f, abs(speed) / 1850)
        return ((offset + (speed * horizon).coerceIn(-12 * step, 12 * step)).coerceIn(0f, limit) /
                step)
            .roundToInt()
    }
}

internal class ReelGlide(from: Float, goal: Float, speed: Float, step: Float) {
    val distance = abs(goal - from)
    val along = if ((goal - from) * speed > 0) abs(speed) else 0f
    val time =
        min(.55f, .17f + .074f * distance / max(1f, step)).let {
            if (along == 0f) it else max(.085f, min(it, 2.8f * distance / along))
        }
    val slope = min(3f, along * time / max(.001f, distance))

    // Same final-frame tolerance as the wallet. Compare to the receipt
    // grabbed at touch-down, not the fractional position on release.
    fun landed(t: Float, remaining: Float) = (1f - t) * time <= .010f && abs(remaining) <= .01f
}

internal fun pageIntent(x: Float, v: Float, width: Float): Int {
    if (width <= 0 || abs(x) < 7) return 0
    val along = if (x < 0) -v else v
    if (along < -260 && abs(x) < width * .56f) return 0
    val distance = abs(x) + min(42f, max(0f, along) * .095f)
    return if (distance >= min(30f, max(22f, width * .068f))) (if (x < 0) 1 else -1) else 0
}
