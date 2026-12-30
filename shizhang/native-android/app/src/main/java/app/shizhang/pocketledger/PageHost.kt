package app.shizhang.pocketledger

import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.*
import androidx.compose.ui.platform.LocalFocusManager
import androidx.compose.ui.semantics.clearAndSetSemantics
import androidx.compose.ui.unit.*
import kotlin.math.*

internal data class Depth(val scale: Float, val radius: Float, val shade: Float, val offset: Float)

internal fun pageDepth(covered: Float, width: Float, full: Boolean, nested: Boolean = false): Depth {
    val p = fraction(covered)
    val amount = if (full) p else 0f
    return Depth(1f - .041f * amount, if (nested) Design.sheet.toFloat() else 14f * amount,
        .30f * p, -min(54f, width * .14f) * amount)
}

private fun List<Route>.coverage() = maxOfOrNull { it.progress } ?: 0f

// Keep the real presenter in its normal tint. The veil lives inside the clip,
// so neither it nor the sheet shadow can outlive the final frame.
internal fun Modifier.presenter(above: List<Route>, colors: Palette, full: Boolean, nested: Boolean = false) =
    graphicsLayer {
        val depth = pageDepth(above.coverage(), size.width / density, full, nested)
        val record = above.firstOrNull()?.takeIf { it.item is RecordSource }
        translationX = if (record?.horizontal == true) depth.offset * density * (1f - record.progress) else 0f
        scaleX = depth.scale
        scaleY = depth.scale
        transformOrigin = TransformOrigin(.5f, 0f)
        translationY = if (nested && full) -10.dp.toPx() * above.coverage() else 0f
        shape = ContinuousCorner(depth.radius, topOnly = nested)
        clip = depth.radius > 0f
    }.drawWithContent {
        drawContent()
        val cover = above.coverage()
        if (cover > 0f) {
            val extra = if (colors.dark) .14f else .095f
            // The UIKit dimmer plus RZPageSheet's extra shade resolve to the same
            // 30% as the side-return veil at takeover. Never stack both veils.
            val shade = pageDepth(cover, 0f, full).shade
            val grand = above.drop(1).coverage()
            if (above.any { it.horizontal } || grand > 0f) {
                drawRect(colors.scrim, alpha = mix(shade, .35f, grand))
            } else {
                val veil = extra * cover
                drawRect(colors.scrim, alpha = (shade - veil) / (1f - veil))
                drawRect(colors.scrim, alpha = veil)
            }
        }
    }

private fun Modifier.behindPush(pages: List<Route>, colors: Palette, full: Boolean) =
    graphicsLayer {
        val p = pages.coverage()
        translationX = if (pages.firstOrNull()?.let { it.item is WalletFlight && !it.horizontal } == true)
            0f else pageDepth(p, size.width / density, full).offset * density
    }.drawWithContent {
        drawContent()
        val p = pages.coverage()
        val turn = pages.firstOrNull()
        if (full && turn?.item is WalletFlight && !turn.horizontal) {
            drawRect(colors.scrim, alpha = .20f * sin(PI.toFloat() * turn.progress).coerceAtLeast(0f))
            drawRect(colors.bg, alpha = phase(turn.progress, .26f, .76f))
        } else if (p > 0f) drawRect(colors.scrim, alpha = pageDepth(p, 0f, full).shade)
    }

private fun Modifier.visibleToUser(visible: Boolean) =
    if (visible) this else clearAndSetSemantics {}

@Composable
internal fun BoxScope.NavigationHost(s: RzState, pages: List<Route>, root: @Composable BoxScope.() -> Unit) {
    val statusTop = WindowInsets.statusBars.getTop(androidx.compose.ui.platform.LocalDensity.current).toFloat()
    val colors = pal
    val level = motion
    val focus = LocalFocusManager.current
    Box(Modifier.fillMaxSize().behindPush(pages, colors, level.full).visibleToUser(pages.isEmpty())) {
        root()
    }
    pages.forEachIndexed { index, page ->
        key(page.serial) {
            val wallet = page.item as? WalletFlight
            Box(
                Modifier.fillMaxSize()
                    .onGloballyPositioned {
                        page.topY = it.positionInRoot().y + if (page.host == null) statusTop else 0f
                        page.panelHeight = it.size.height.toFloat()
                    }
                    .returnGesture(page, s, level)
                    .behindPush(pages.drop(index + 1), colors, level.full)
                    .graphicsLayer {
                        val shared = wallet != null && !page.horizontal && level.full
                        translationX = if (!shared && (level.full || page.tracking))
                            size.width * (1f - page.progress) else 0f
                        alpha = when {
                            shared -> phase(page.progress, .52f, 1f)
                            level.full || page.tracking -> 1f
                            else -> page.progress
                        }
                        translationY = if (shared) (1 - alpha) * 23.dp.toPx() else 0f
                    }
                    .background(colors.sheet)
                    .pointerInput(focus) { detectTapGestures { focus.clearFocus() } }
                    .visibleToUser(page === s.navigation.top && !page.closing && !s.busy)
                    .then(if (page.host == null) Modifier.statusBarsPadding().navigationBarsPadding() else Modifier)
                    .then(if (page === s.navigation.top) Modifier.imePadding() else Modifier)
            ) { LayerBody(page) }
            if (wallet != null && level.full && !page.horizontal) WalletTurn(page, wallet)
        }
    }
}

@Composable
internal fun BoxScope.SheetHost(s: RzState, sheets: List<Route>, inset: Dp) {
    val level = motion
    val focus = LocalFocusManager.current
    val dark = pal.dark
    val colors = rememberPalette(s, dark, elevated = true)
    val shape = ContinuousCorner(Design.sheet.toFloat(), topOnly = true)
    CompositionLocalProvider(LocalInk provides colors) {
        sheets.forEachIndexed { index, page ->
            key(page.serial) {
                val record = page.item as? RecordSource
                val shared = record != null && level.full && page.deletedBill == null &&
                    s.navigation.top === page && s.foreground && s.book.byId.containsKey(page.key)
                val pushes = s.sheets.layers.filter { it.host === page }
                val panel = when (val item = page.item) {
                    is DatePick -> Modifier.height(if (item.home) 552.dp else 504.dp)
                    is SavingsPart -> Modifier.height(PartSheetHeight.dp)
                    is TimePick -> Modifier.height(344.dp)
                    is Question, is Input -> Modifier.wrapContentHeight()
                    is Choice -> if (item.compact)
                        Modifier.height((if ('\n' in item.title) 192.dp else 98.dp) + (Design.form + Design.stroke) * item.list.size.coerceAtLeast(2))
                        else Modifier.fillMaxHeight()
                    is CategoryPick -> if (item.parent.isNotEmpty())
                        Modifier.fillMaxHeight(animateFloatAsState(
                            if (page.expanded) 1f else .64f, level.spec(Motion.settle), label = "展开分类"
                        ).value)
                        else Modifier.fillMaxHeight()
                    else -> Modifier.fillMaxHeight()
                }
                Box(
                    Modifier.align(Alignment.BottomCenter).fillMaxWidth().padding(top = inset + 12.dp)
                        .onGloballyPositioned {
                            page.topY = it.positionInRoot().y
                            page.panelHeight = it.size.height.toFloat()
                        }
                        .returnGesture(page, s, level)
                        .graphicsLayer {
                            val moving = level.full || page.tracking || page.horizontal
                            val shift = if (moving) 1f - page.progress else 0f
                            translationX = if (page.horizontal) size.width * shift else 0f
                            translationY = if (page.horizontal) 0f else size.height * shift
                            alpha = if (moving) 1f else page.progress
                            if (!page.horizontal) {
                                if (s.arrival?.page === page && page.closing) {
                                    translationY = 0f
                                    alpha = phase(page.progress, 0f, .85f)
                                } else if (page.deletedBill != null) {
                                    translationY = 24.dp.toPx() * shift
                                    alpha = page.progress
                                } else if (shared && !page.recordReturning) {
                                    alpha = fraction(page.progress * 1.82f)
                                    translationY = shift * shift * 26.dp.toPx()
                                }
                            }
                            if (page.progress == 0f) alpha = 0f
                        }
                        .surfaceShadow(Design.sheet, ReturnShadow, colors)
                        .presenter(sheets.drop(index + 1), colors, level.full, nested = true)
                        .clip(shape)
                        .background(colors.sheet)
                        .pointerInput(focus) { detectTapGestures { focus.clearFocus() } }
                        .visibleToUser(page === sheets.last() && !page.closing && !s.busy)
                        .navigationBarsPadding()
                        .then(if (page === sheets.last() && page.name != "entry") Modifier.imePadding() else Modifier)
                        .then(panel)
                        .then(if (shared)
                            Modifier.onGloballyPositioned { record.panel = it } else Modifier)
                ) {
                    if (pushes.isEmpty() && (page.item is Question || page.item is Input)) LayerBody(page)
                    else NavigationHost(s, pushes) { LayerBody(page) }
                }
                if (shared) RecordFlight(page, record)
            }
        }
    }
}
