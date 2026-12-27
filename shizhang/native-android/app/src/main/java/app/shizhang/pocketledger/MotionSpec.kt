package app.shizhang.pocketledger

import android.view.HapticFeedbackConstants
import android.view.View
import androidx.compose.runtime.*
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

    fun ms(duration: Int) =
        when (this) {
            Standard -> duration
            Reduced -> min(120, duration)
            Off -> 0
        }

    val full
        get() = this == Standard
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
