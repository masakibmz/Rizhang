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

internal class WalletFlight(
    val source: StackPose,
    val deckWidth: Float,
    val deckTop: Float,
    val deckHeight: Float,
    val mini: Boolean,
    val heading: Float = 30f,
    val logo: Float = 32f,
) {
    val scroll = ScrollState(0)
    val detailWidth = deckWidth
    val initial =
        source.copy(y = source.y + deckTop, scale = source.scale * deckWidth / detailWidth)

    fun pose(page: Route, density: Float): StackPose {
        val dest = (page.topY - scroll.value) / density + Design.navHeader.value + 8f + detailWidth / PassRatio / 2
        return turnPose(initial, dest, page.progress)
    }

    fun inDeck(page: Route, density: Float): StackPose {
        if (page.progress <= 0f) return source
        if (turnAboveDeck(source, page.progress)) return source.copy(alpha = 0f)
        val p = pose(page, density)
        return p.copy(y = p.y - deckTop, scale = p.scale * detailWidth / deckWidth)
    }
}

internal fun GraphicsLayerScope.applyPose(p: StackPose) {
    translationX = p.dx.dp.toPx()
    translationY = p.y.dp.toPx() - size.height / 2
    scaleX = p.scale
    scaleY = p.scale
    rotationX = p.pitch * 57.29578f
    rotationY = safeYaw(p.yaw) * 57.29578f
    rotationZ = p.roll * 57.29578f
    cameraDistance = 4.6f * size.height.coerceAtLeast(1f)
    alpha = fraction(p.alpha)
}

internal fun walletRetreat(progress: Float) = 1f - .065f * phase(progress, .058f, .955f)

@Composable
internal fun CardBack() {
    val scrim = pal.scrim
    Box(Modifier.fillMaxSize().background(rgb(0x253853)).background(
        Brush.verticalGradient(listOf(scrim.copy(.12f), scrim.copy(.58f)))
    ).drawWithContent {
        drawContent()
        drawRect(rgb(0x161820), Offset(0f, size.height * .12f), Size(size.width, size.height * .22f))
        drawRoundRect(Color.White.copy(.82f), Offset(size.width * .1f, size.height * .43f),
            Size(size.width * .8f, size.height * .16f), CornerRadius(3.dp.toPx()))
    })
}

internal fun GraphicsLayerScope.passShadow(p: StackPose) {
    val full = walletFull(p.face)
    shadowElevation = (3 + 3 * full + 8 * p.lift).dp.toPx()
    spotShadowColor = Color.Black.copy(.12f + .085f * (full + p.lift))
    shape = round(22)
}

internal fun Modifier.glint(pose: () -> StackPose): Modifier = drawWithContent {
    drawContent()
    val p = pose()
    val intensity = fraction(p.lift + abs(sin(p.yaw)) * .35f)
    if (intensity > 0 && size.width > 0) {
        val center = size.width * (.48f + sin(p.yaw) * .54f + p.roll * .55f)
        drawRect(
            Brush.linearGradient(
                listOf(Color.Transparent, Color.White.copy(.22f * intensity), Color.Transparent),
                Offset(center - size.width * .25f, size.height * .36f),
                Offset(center + size.width * .25f, size.height * .64f),
            )
        )
    }
}

@Composable
internal fun BoxScope.WalletTurn(page: Route, flight: WalletFlight) {
    val s = rz
    val density = LocalDensity.current.density
    val resting by remember(page) { derivedStateOf { page.progress >= 1f } }
    if (resting) return
    val pose = remember(page, density) { derivedStateOf { flight.pose(page, density) } }
    val back by remember(pose) { derivedStateOf { cos(pose.value.yaw) < 0 } }
    val cardWidth = flight.detailWidth
    // Match a clipped grid row or a scrolled detail at rest, then release
    // the clip as the card leaves the viewport.
    Box(
        Modifier.fillMaxSize().drawWithContent {
            val t = page.progress
            if (t <= 0f || t >= 1f || !turnAboveDeck(flight.source, t)) return@drawWithContent
            val gridClip = if (flight.mini) 1f - phase(t, 0f, .26f) else 0f
            val headerClip =
                if (flight.scroll.value > 0) (page.topY + Design.navHeader.toPx()) * phase(t, .71f, 1f) else 0f
            val top = max(headerClip, flight.deckTop.dp.toPx() * gridClip)
            val bottom = mix(size.height, (flight.deckTop + flight.deckHeight).dp.toPx(), gridClip)
            clipRect(top = top, bottom = bottom) { this@drawWithContent.drawContent() }
        }
    ) {
        Box(
            Modifier.align(Alignment.TopCenter)
                .width(cardWidth.dp)
                .aspectRatio(PassRatio)
                .graphicsLayer {
                    val p = pose.value
                    applyPose(p)
                    if (back) rotationY += 180f
                    passShadow(p)
                    clip = true
                }
                .pointerInput(page) {
                    detectTapGestures {
                        if (!page.closing && s.stack.lastOrNull() === page) s.pop()
                    }
                }
        ) {
            if (back) CardBack() else {
                Pass(page.key, Modifier.fillMaxWidth(), outerShadow = true,
                    face = { pose.value.face }, heading = flight.heading, logoSide = flight.logo,
                    miniWidth = if (flight.mini) flight.deckWidth * flight.source.scale else 0f,
                    miniAlpha = { if (flight.mini) 1 - phase(page.progress, .34f, .46f) else 0f })
                Box(Modifier.fillMaxSize().glint { pose.value })
            }
        }
    }
}
