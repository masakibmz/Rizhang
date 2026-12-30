package app.shizhang.pocketledger

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.drawWithContent
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.withTransform
import androidx.compose.ui.graphics.layer.GraphicsLayer
import androidx.compose.ui.graphics.layer.drawLayer
import androidx.compose.ui.layout.*
import androidx.compose.ui.unit.toSize
import kotlin.math.*

internal class RecordAnchors {
    var owner by mutableStateOf<Route?>(null)
    var amountText by mutableStateOf<String?>(null)
    val views = arrayOfNulls<LayoutCoordinates>(3)

    fun frames(): List<Rect>? =
        views.map {
            if (it?.isAttached != true || it.size.width == 0 || it.size.height == 0) return null
            // A partially visible row still has a full-sized line of text.
            Rect(it.positionInRoot(), it.size.toSize())
        }
}

internal class RecordSource(val anchor: RecordAnchors, val start: List<Rect>) {
    var panel by mutableStateOf<LayoutCoordinates?>(null)
    var original by mutableStateOf<GraphicsLayer?>(null)
    var recorded by mutableIntStateOf(0)

    fun release(page: Route) {
        if (anchor.owner === page) anchor.owner = null
        recorded = 0
        original = null
        layers.fill(null)
        targets.views.fill(null)
        panel = null
    }

    fun flying(page: Route): Boolean =
        anchor.owner === page && !page.recordReturning && recordInFlight(page.progress, page.horizontal, page.deletedBill != null) &&
            original != null && recorded == 7 && panel?.isAttached == true &&
            anchor.views.all { it?.isAttached == true } && targets.views.all { it?.isAttached == true }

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
    if (busy || navigation.transitioning || navigation.top?.name == "detail") return
    val frames = anchors.frames()
    open("detail", row.id, if (frames == null) null else RecordSource(anchors, frames))
}

@Composable
internal fun Modifier.recordPart(anchors: RecordAnchors, i: Int, row: Bill, amount: String? = null): Modifier {
    if (i == 2) SideEffect { anchors.amountText = amount }
    val page = anchors.owner
    val source = page?.item as? RecordSource
    DisposableEffect(anchors, i, row.id) {
        onDispose {
            anchors.views[i] = null
            anchors.owner?.let { (it.item as? RecordSource)?.release(it) }
        }
    }
    val measured = onGloballyPositioned { anchors.views[i] = it }
    if (page == null || source == null || page.key != row.id) return measured
    val actor = measured.graphicsLayer { alpha = if (source.flying(page)) 0f else 1f }
    if (i != 2) return actor
    val original = rememberGraphicsLayer()
    DisposableEffect(source, original) {
        onDispose { if (source.original === original) source.original = null }
    }
    return actor.drawWithContent {
        original.record { this@drawWithContent.drawContent() }
        source.original = original
        drawLayer(original)
    }
}

internal fun amountMix(p: Float) = fraction((p - .16f) / .31f)
internal fun recordInFlight(p: Float, horizontal: Boolean, deleted: Boolean) =
    p > 0f && p < 1f && !horizontal && !deleted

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
internal fun Modifier.recordTarget(page: Route, index: Int, amount: String? = null): Modifier {
    if (page.deletedBill != null) return this
    val source = page.item as? RecordSource ?: return this
    if (!motion.full || source.anchor.owner !== page) return this
    if (index == 2) SideEffect { source.targets.amountText = amount }
    val layer = rememberGraphicsLayer()
    DisposableEffect(source, index, layer) {
        onDispose {
            if (source.layers[index] === layer) {
                source.layers[index] = null
                source.targets.views[index] = null
                source.recorded = source.recorded and (1 shl index).inv()
            }
        }
    }
    return onGloballyPositioned {
            source.targets.views[index] = it
            source.layers[index] = layer
        }
        .drawWithContent {
            layer.record { this@drawWithContent.drawContent() }
            source.recorded = source.recorded or (1 shl index)
            if (!source.flying(page)) drawLayer(layer)
        }
}

internal fun recordScale(start: Rect, goal: Rect, index: Int): Float {
    val height = start.height / max(1f, goal.height)
    return if (index == 2) height else min(height, start.width / max(1f, goal.width))
}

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
        val p = if (source.flying(page)) page.progress else 1f
        alpha = fraction((p - .23f) / .77f)
        if (p < 1f) {
            val from = source.start[2].center.y
            val to = source.destination(2, page.topY)?.center?.y ?: from
            translationY = fieldsOffset(from, to, p, density)
        } else translationY = 0f
    }
}

private fun DrawScope.drawActor(layer: GraphicsLayer, center: Offset, scale: Float, opacity: Float) {
    if (opacity <= 0f) return
    val bounds = layer.size.toSize()
    withTransform({
        translate(center.x - bounds.width / 2, center.y - bounds.height / 2)
        scale(scale, scale, bounds.center)
    }) {
        if (opacity >= 1f) drawLayer(layer)
        else drawContext.canvas.withSaveLayer(Rect(Offset.Zero, bounds), Paint().apply { alpha = opacity }) {
            drawLayer(layer)
        }
    }
}

@Composable
internal fun RecordFlight(page: Route, source: RecordSource) {
    DisposableEffect(page, source) {
        source.anchor.owner = page
        onDispose { source.release(page) }
    }
    Canvas(Modifier.fillMaxSize().graphicsLayer()) {
        if (!source.flying(page)) return@Canvas
        val p = page.progress
        val original = source.original ?: return@Canvas
        val goals = source.start.indices.map { source.destination(it, page.topY) ?: return@Canvas }
        val opacity = if (goals[0].center.y < page.topY + 18 * density) fraction((1 - p) * 6) else 1f
        for (i in source.start.indices) {
            val layer = source.layers[i] ?: return@Canvas
            val goal = goals[i]
            val r = source.start[i]
            val ratio = recordScale(r, goal, i)
            val at = elementCenter(r.center, goal.center, p, i, density)
            val blend = if (i == 2 && source.anchor.amountText != source.targets.amountText) amountMix(p) else 1f
            if (i == 2) drawActor(original, at, mix(1f, 1f / max(.08f, ratio), p), opacity * (1 - blend))
            drawActor(layer, at, mix(ratio, 1f, p), opacity * blend)
        }
    }
}
