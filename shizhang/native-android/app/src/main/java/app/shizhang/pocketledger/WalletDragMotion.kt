package app.shizhang.pocketledger

import androidx.compose.ui.geometry.Offset
import kotlin.math.*

internal fun safeYaw(a: Float) =
    if (abs(cos(a)) < .003f) a + if (sin(a) > 0) .004f else -.004f else a

// Row vectors of WalletLayout.h's constant-depth projection, in unscaled card coordinates.
internal class CardProjection(p: StackPose, height: Float) {
    private val a = cos(p.pitch)
    private val b = sin(p.pitch)
    private val c = cos(safeYaw(p.yaw))
    private val d = sin(safeYaw(p.yaw))
    private val e = cos(p.roll)
    private val f = sin(p.roll)
    private val scale = p.scale
    private val camera = 4.6f * height

    fun project(x: Float, y: Float): Offset {
        val k = scale / (1 + scale * (x * d - y * b * c) / camera)
        val u = x * c + y * b * d
        return Offset(k * (u * e - y * a * f), k * (u * f + y * a * e))
    }

    fun lowerEdge(h: Float): Float {
        val x = h * PassRatio * .5f - 22
        var edge = project(-x, h * .5f).y
        for (i in -6..6) {
            val angle = i * PI.toFloat() / 12
            edge = max(edge, project((if (i < 0) -x else x) + 22 * sin(angle), h * .5f - 22 + 22 * cos(angle)).y)
        }
        return edge
    }
}

internal fun StackPose.grab(x: Float, y: Float): Offset {
    val a = x - dx
    val b = y - this.y
    return Offset(a * cos(roll) + b * sin(roll), b * cos(roll) - a * sin(roll)) / scale
}

internal class DampAxis(var angle: Float = 0f) {
    private var rate = 0f
    fun step(target: Float, dt: Float): Float {
        if (dt <= 0f) return angle
        if (dt > .6f) {
            rate = 0f
            angle = target
        } else {
            val offset = angle - target
            val v = rate + 20 * offset
            val decay = exp(-20 * dt)
            angle = target + (offset + v * dt) * decay
            rate = (rate - 20 * v * dt) * decay
        }
        return angle
    }
}

internal class WalletTilt(initial: StackPose) {
    private val x = DampAxis(initial.pitch)
    private val y = DampAxis(initial.yaw)
    private val z = DampAxis(initial.roll)
    fun step(p: StackPose, velocity: Offset, anchor: Offset, width: Float, height: Float, dt: Float): StackPose {
        val (vx, vy) = velocity
        return p.copy(
            pitch = x.step((.00016f * vy - .12f * anchor.y / height).coerceIn(-.20f, .20f), dt),
            yaw = y.step((-.0001f * vx + .11f * anchor.x / width).coerceIn(-.13f, .13f), dt),
            roll = z.step((.000065f * vx - .00005f * vy * anchor.x / width).coerceIn(-.075f, .075f), dt),
        )
    }
}

internal fun foldEdge(x: Float, y: Float, width: Float, top: Float, bottom: Float) = when {
    x < 36 -> -1
    x > width - 36 -> 1
    y < top + 36 -> 1
    y > bottom - 36 -> -1
    else -> 0
}
