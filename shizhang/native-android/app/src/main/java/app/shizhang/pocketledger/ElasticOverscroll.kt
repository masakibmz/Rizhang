package app.shizhang.pocketledger

import androidx.compose.animation.core.animate
import androidx.compose.foundation.OverscrollEffect
import androidx.compose.foundation.OverscrollFactory
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.input.nestedscroll.NestedScrollSource
import androidx.compose.ui.layout.*
import androidx.compose.ui.node.LayoutModifierNode
import androidx.compose.ui.unit.*
import kotlin.math.*

// Compress only unconsumed vertical travel. At either boundary the derivative
// decays with displacement, so reversing direction unwinds the same path.
internal fun rubberBand(distance: Float, viewport: Float): Float {
    if (viewport <= 0f) return 0f
    return distance * .55f / (1f + abs(distance) * .55f / viewport)
}

internal data class ElasticOverscroll(val level: Movement) : OverscrollFactory {
    override fun createOverscrollEffect(): OverscrollEffect = VerticalBounce(level)
}

private class VerticalBounce(private val level: Movement) : OverscrollEffect {
    private var pull by mutableFloatStateOf(0f)
    private var generation = 0
    private var height = 0f
    override val isInProgress get() = pull != 0f

    // Move the actual layout layer so shared-element coordinates follow the list.
    override val node: Modifier.Node = object : Modifier.Node(), LayoutModifierNode {
        override fun MeasureScope.measure(measurable: Measurable, constraints: Constraints): MeasureResult {
            val child = measurable.measure(constraints)
            height = child.height.toFloat()
            return layout(child.width, child.height) {
                child.placeWithLayer(0, 0) { translationY = rubberBand(pull, height) }
            }
        }

        override fun onDetach() {
            generation++
            pull = 0f
        }
    }

    override fun applyToScroll(
        delta: Offset,
        source: NestedScrollSource,
        performScroll: (Offset) -> Offset,
    ): Offset {
        if (!level.full || source != NestedScrollSource.UserInput || delta.y == 0f)
            return performScroll(delta)
        generation++
        val unwind = if (pull * delta.y < 0f) sign(delta.y) * min(abs(delta.y), abs(pull)) else 0f
        pull += unwind
        val remaining = delta - Offset(0f, unwind)
        val consumed = performScroll(remaining)
        val unused = remaining.y - consumed.y
        if (abs(unused) > .5f) pull += unused
        return consumed + Offset(0f, unwind + if (abs(unused) > .5f) unused else 0f)
    }

    override suspend fun applyToFling(velocity: Velocity, performFling: suspend (Velocity) -> Velocity) {
        val token = ++generation
        try {
            val remaining = velocity - performFling(velocity)
            if (!level.full || token != generation || (pull == 0f && abs(remaining.y) < 1f)) return
            val speed = remaining.y.coerceIn(-height * 4f, height * 4f)
            animate(pull, 0f, initialVelocity = speed, animationSpec = level.spec(Motion.settle)) { v, _ ->
                if (generation == token) pull = v
            }
        } finally {
            if (generation == token) pull = 0f
        }
    }
}
