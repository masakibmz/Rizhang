package app.shizhang.pocketledger

import androidx.compose.animation.*
import androidx.compose.animation.core.*
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.shape.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.*
import androidx.compose.ui.input.pointer.*
import androidx.compose.ui.layout.*
import androidx.compose.ui.platform.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.unit.*
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*

internal class RecordAnchors(val ticket: Boolean) {
    val views = arrayOfNulls<LayoutCoordinates>(3)

    fun frames(): List<Rect>? =
        views.map { if (it?.isAttached == true) it.boundsInRoot() else return null }
}

internal data class RecordSource(val anchor: RecordAnchors, val start: List<Rect>)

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

@Composable
internal fun BoxScope.RecordFlight(page: Route, source: RecordSource) {
    val b = bk
    val row = b.byId[page.key] ?: return
    val c = pal
    val d = LocalDensity.current.density
    val finished by remember(page) { derivedStateOf { page.progress >= 1f || page.progress <= 0f } }
    if (finished) return
    BoxWithConstraints(Modifier.fillMaxSize().clearAndSetSemantics {}) {
        val y = page.topY + 81 * d
        val w = constraints.maxWidth.toFloat()
        val sign = if (row.move || b.hidden) "" else if (row.credit) "+" else "−"
        for (i in 0..2) {
            val r = source.start[i]
            val goal =
                Offset(
                    w / 2,
                    y +
                        d *
                            when (i) {
                                0 -> 28
                                1 -> 81
                                else -> 125
                            },
                )
            val targetW = if (i == 0) 56 * d else max(1f, w - 72 * d)
            val targetH = (if (i == 0) 56 else if (i == 1) 27 else 48) * d
            val base = if (i == 2) 42f else if (i == 1) 22f else 56f
            val scaleStart = (r.height / (base * d)).coerceIn(.25f, 1.4f)
            val start =
                if (i == 1)
                    Offset(
                        r.left + min(r.width, b.label(row).length * r.height * .8f) / 2,
                        r.center.y,
                    )
                else r.center
            val cell =
                Modifier.size((targetW / d).dp, (targetH / d).dp).graphicsLayer {
                    val p = page.progress
                    val at = elementCenter(start, goal, p, i, d)
                    translationX = at.x - size.width * .5f
                    translationY = at.y - size.height * .5f
                    scaleX = mix(scaleStart, 1f, p)
                    scaleY = scaleX
                }
            when (i) {
                0 -> Tile(row.label, 56, row.category, cell)
                1 ->
                    Box(cell, contentAlignment = Alignment.Center) {
                        FitLabel(b.label(row), 18, c.ink, Bold)
                    }
                else ->
                    Box(cell, contentAlignment = Alignment.Center) {
                        // Keep the digits on a single baseline. Only the prefix changes.
                        val detail by remember(page) { derivedStateOf { page.progress > .5f } }
                        val amount =
                            if (detail) money(row.amount, b.hidden)
                            else sign + money(row.amount, b.hidden, source.anchor.ticket)
                        AmountText(
                            amount,
                            36,
                            c.bill(row),
                            Bold,
                            Modifier.graphicsLayer {
                                alpha = .85f + .15f * min(1f, abs(page.progress - .5f) * 10f)
                            },
                        )
                    }
            }
        }
    }
}
