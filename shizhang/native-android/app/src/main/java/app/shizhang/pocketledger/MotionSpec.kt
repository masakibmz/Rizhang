package app.shizhang.pocketledger

import android.view.HapticFeedbackConstants
import android.view.View
import androidx.compose.runtime.*
import androidx.compose.animation.core.*
import kotlin.math.*

object Motion {
    const val tap = 160
    const val fade = 140
    const val settle = 260
    const val expand = 340
    const val period = 360
    const val focus = 220
    const val damping = .91f
}

enum class Movement {
    Standard,
    Reduced,
    Off;

    fun ms(duration: Int) = if (duration <= 0) 0 else
        when (this) {
            Standard -> duration
            Reduced -> min(120, duration)
            Off -> 0
        }

    val full
        get() = this == Standard
}

// The first zero-velocity point of an underdamped unit step is π / ωd.
// Use the 99.9% settling point for the critically damped reduced-motion response.
internal fun springStiffness(ms: Int, damping: Float): Float {
    val omega = (if (damping < 1f) PI / sqrt(1.0 - damping * damping) else 9.2334) *
        1000 / ms.coerceAtLeast(1)
    return (omega * omega).toFloat()
}

fun <T> Movement.spec(duration: Int): FiniteAnimationSpec<T> {
    val ms = ms(duration)
    if (ms == 0) return snap()
    return TimedSpring(ms, if (full) Motion.damping else 1f)
}

// Keep Compose's per-component velocity on retarget, but end on the specified frame,
// independently of the units and visibility threshold of the animated property.
private data class TimedSpring<T>(val ms: Int, val damping: Float) : FiniteAnimationSpec<T> {
    override fun <V : AnimationVector> vectorize(
        converter: TwoWayConverter<T, V>
    ): VectorizedFiniteAnimationSpec<V> {
        val spring = spring<T>(damping, springStiffness(ms, damping)).vectorize(converter)
        return object : VectorizedFiniteAnimationSpec<V> by spring {
            override fun getDurationNanos(initialValue: V, targetValue: V, initialVelocity: V) =
                ms * 1_000_000L
        }
    }
}

val LocalMotion = staticCompositionLocalOf { Movement.Standard }
val motion: Movement
    @Composable get() = LocalMotion.current

fun fraction(t: Float) = t.coerceIn(0f, 1f)

fun mix(a: Float, b: Float, t: Float) = a + (b - a) * t

fun easeOut(t: Float): Float {
    val u = 1 - fraction(t)
    return 1 - u * u * u
}

fun smooth(t: Float): Float {
    val p = fraction(t)
    return p * p * (3 - 2 * p)
}

fun phase(t: Float, start: Float, end: Float) = smooth((t - start) / (end - start))

fun glideAt(t: Float, slope: Float): Float {
    val u = 1 - fraction(t)
    return 1 - u * u * (1 + (2 - slope.coerceIn(0f, 3f)) * (1 - u))
}

// Drive all moving layers from elapsed frame time, including missed refreshes.
suspend fun frames(ms: Int, draw: (Float) -> Unit) {
    if (ms <= 0) {
        draw(1f)
        return
    }
    val start = withFrameNanos { it }
    var t = 0f
    while (t < 1f) {
        withFrameNanos { now ->
            t = fraction((now - start) / 1_000_000f / ms)
            draw(t)
        }
    }
}

enum class Pulse {
    Light,
    Select,
    Save,
    Warn,
    Key,
}

private var lastFeedback = 0L

fun View.pulse(type: Pulse = Pulse.Select) {
    val now = android.os.SystemClock.uptimeMillis()
    if (type == Pulse.Select || type == Pulse.Light) {
        if (now - lastFeedback < 45) return
        lastFeedback = now
    }
    val kind =
        when (type) {
            Pulse.Light -> HapticFeedbackConstants.VIRTUAL_KEY
            Pulse.Select -> HapticFeedbackConstants.CLOCK_TICK
            Pulse.Key -> HapticFeedbackConstants.KEYBOARD_TAP
            Pulse.Save ->
                if (android.os.Build.VERSION.SDK_INT >= 30) HapticFeedbackConstants.CONFIRM
                else HapticFeedbackConstants.VIRTUAL_KEY
            Pulse.Warn ->
                if (android.os.Build.VERSION.SDK_INT >= 30) HapticFeedbackConstants.REJECT
                else HapticFeedbackConstants.LONG_PRESS
        }
    performHapticFeedback(kind)
}
