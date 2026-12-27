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

internal data class WalletFlight(val source: StackPose, val mini: Boolean)

internal fun GraphicsLayerScope.applyPose(p: StackPose) {
    translationX = p.dx.dp.toPx()
    translationY = p.y.dp.toPx() - size.height / 2
    scaleX = p.scale
    scaleY = p.scale
    rotationX = p.pitch * 57.29578f
    rotationY = p.yaw * 57.29578f
    rotationZ = p.roll * 57.29578f
    cameraDistance = 4.6f * size.height.coerceAtLeast(1f)
    alpha = fraction(p.alpha)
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
    val d = LocalDensity.current
    val s = rz
    val target = with(d) { page.topY.toDp().value } + 69f
    val resting by remember(page) { derivedStateOf { page.progress >= 1f && !page.closing } }
    if (resting) return
    BoxWithConstraints(Modifier.fillMaxWidth().padding(horizontal = 18.dp)) {
        val w = maxWidth.value
        val dest = target + w / PassRatio / 2
        val pose =
            remember(flight, dest) {
                derivedStateOf { turnPose(flight.source, dest, page.progress) }
            }
        val back by remember(pose) { derivedStateOf { cos(pose.value.yaw) < 0 } }
        val small by remember(flight) { derivedStateOf { flight.mini && page.progress < .4f } }
        val peek by remember(pose) { derivedStateOf { pose.value.face < .24f } }
        Box(
            Modifier.fillMaxWidth()
                .aspectRatio(PassRatio)
                .graphicsLayer {
                    val p = pose.value
                    applyPose(p)
                    if (back) rotationY += 180f
                    shadowElevation = (5 + 9 * p.lift).dp.toPx()
                    shape = round(22)
                    clip = true
                }
                .pointerInput(page) {
                    detectTapGestures {
                        if (!page.closing && s.stack.lastOrNull() === page) s.pop()
                    }
                }
        ) {
            if (back) {
                Box(Modifier.fillMaxSize().background(rgb(0x1c2638))) {
                    Box(
                        Modifier.fillMaxWidth()
                            .padding(top = 30.dp)
                            .height(42.dp)
                            .background(Color.Black.copy(.62f))
                    )
                    Glyph(
                        "Sunrise",
                        32,
                        Color.White.copy(.64f),
                        Modifier.align(Alignment.BottomEnd).padding(20.dp),
                    )
                }
            } else {
                Pass(
                    page.key,
                    Modifier.fillMaxWidth(),
                    peek = peek,
                    mini = small,
                    outerShadow = true,
                )
                Box(Modifier.fillMaxSize().glint { pose.value })
            }
        }
    }
}
