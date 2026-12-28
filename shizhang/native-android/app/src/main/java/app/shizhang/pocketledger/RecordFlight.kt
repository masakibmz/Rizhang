package app.shizhang.pocketledger

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.drawWithContent
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.withTransform
import androidx.compose.ui.graphics.layer.GraphicsLayer
import androidx.compose.ui.graphics.layer.drawLayer
import androidx.compose.ui.layout.*
import androidx.compose.ui.unit.toSize
import kotlin.math.*

internal class RecordAnchors {
    val views = arrayOfNulls<LayoutCoordinates>(3)

    fun frames(): List<Rect>? =
        views.map {
            if (it?.isAttached != true || it.size.width == 0 || it.size.height == 0) return null
            // A partially visible row still has a full-sized line of text.
            Rect(it.positionInRoot(), it.size.toSize())
        }
}

internal class RecordSource(val anchor: RecordAnchors, val start: List<Rect>) {
    var panel: LayoutCoordinates? = null
    val targets = RecordAnchors()
    val layers = arrayOfNulls<GraphicsLayer>(3)

    // Measure inside the sheet so its entrance translation never enters the destination.
    fun destination(index: Int, top: Float): Rect? {
        val parent = panel?.takeIf { it.isAttached } ?: return null
        val child = targets.views[index]?.takeIf { it.isAttached } ?: return null
        val offset = parent.localPositionOf(child, Offset.Zero)
        return Rect(offset + Offset(0f, top), child.size.toSize())
    }
}

internal fun RzState.openRecord(row: Bill, anchors: RecordAnchors) {
    val frames = anchors.frames()
    open("detail", row.id, if (frames == null) null else RecordSource(anchors, frames))
}

@Composable
internal fun Modifier.recordPart(anchors: RecordAnchors, i: Int, row: Bill): Modifier {
    val route =
        rz.sheets.layers.firstOrNull {
            it.key == row.id && (it.item as? RecordSource)?.anchor === anchors
        }
    val full = motion.full
    return onGloballyPositioned { anchors.views[i] = it }
        .graphicsLayer { alpha = if (route != null && full && route.progress > 0f) 0f else 1f }
}

internal fun elementCenter(a: Offset, b: Offset, p: Float, index: Int, d: Float): Offset {
    val arc = sin(p * PI.toFloat()) * d
    return Offset(
        mix(a.x, b.x, p) +
            arc *
                when (index) {
                    0 -> -19
                    2 -> 10
                    else -> 0
                },
        mix(a.y, b.y, p) -
            arc *
                when (index) {
                    0 -> 23
                    1 -> 5
                    else -> 0
                },
    )
}

// Record the actual detail elements. The moving and resting glyphs have the exact
// same font, baseline, fitted size and constraints, even with system font scaling.
@Composable
internal fun Modifier.recordTarget(page: Route, index: Int): Modifier {
    if (page.deletedBill != null) return this
    val source = page.item as? RecordSource ?: return this
    if (!motion.full) return this
    val layer = rememberGraphicsLayer()
    val atRest by remember(page) { derivedStateOf { page.progress >= 1f } }
    return onGloballyPositioned {
            source.targets.views[index] = it
            source.layers[index] = layer
        }
        .drawWithContent {
            if (atRest) drawContent() else layer.record { this@drawWithContent.drawContent() }
        }
}

internal fun recordScale(start: Rect, goal: Rect, index: Int): Float {
    val height = start.height / max(1f, goal.height)
    return if (index == 2) height else min(height, start.width / max(1f, goal.width))
}

internal fun recordOrigin(start: Rect, goal: Rect, index: Int, scale: Float): Offset =
    // Keep the trailing digits anchored when the compact sign changes to a currency prefix.
    if (index == 2) Offset(start.right - goal.width * scale / 2, start.center.y) else start.center

internal fun fieldsOffset(from: Float, to: Float, p: Float, density: Float): Float {
    val remaining = 1f - fraction((p - .23f) / .77f)
    return max(35f * density * remaining * remaining, (from - to) * (1f - p))
}

@Composable
internal fun Modifier.recordFields(page: Route): Modifier {
    if (page.deletedBill != null) return this
    val source = page.item as? RecordSource ?: return this
    if (!motion.full) return this
    return graphicsLayer {
        val p = page.progress
        alpha = fraction((p - .23f) / .77f)
        if (p < 1f) {
            val from = source.start[2].center.y
            val to = source.destination(2, page.topY)?.center?.y ?: from
            translationY = fieldsOffset(from, to, p, density)
        } else translationY = 0f
    }
}

@Composable
internal fun RecordFlight(page: Route, source: RecordSource) {
    Canvas(Modifier.fillMaxSize().graphicsLayer()) {
        val p = page.progress
        if (p <= 0f || p >= 1f) return@Canvas
        for (i in source.start.indices) {
            val layer = source.layers[i] ?: continue
            val goal = source.destination(i, page.topY) ?: continue
            val r = source.start[i]
            val ratio = recordScale(r, goal, i)
            val start = recordOrigin(r, goal, i, ratio)
            val at = elementCenter(start, goal.center, p, i, density)
            val factor = mix(ratio, 1f, p)
            withTransform({
                translate(at.x - goal.width / 2, at.y - goal.height / 2)
                scale(factor, factor, Offset(goal.width / 2, goal.height / 2))
            }) {
                drawLayer(layer)
            }
        }
    }
}
