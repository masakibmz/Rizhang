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

@Composable
internal fun Celebration(message: String) {
    val level = motion
    var t by remember { mutableFloatStateOf(0f) }
    var finished by remember { mutableStateOf(false) }
    LaunchedEffect(level) {
        if (level.full) frames(1320) { t = it * 1.32f }
        else {
            t = .6f
            delay(1050)
        }
        finished = true
    }
    if (finished) return
    val palette = remember {
        listOf(0x56dbb0, 0xffbf4b, 0xff7993, 0x81b8ff, 0xb498ff, 0x42c9dc).map(::rgb)
    }
    BoxWithConstraints(Modifier.fillMaxSize()) {
        val y = maxHeight * .385f - 64.dp
        Column(
            Modifier.align(Alignment.TopCenter)
                .offset(y = y)
                .size(188.dp, 128.dp)
                .graphicsLayer {
                    val arrive = fraction(t / .34f)
                    val fade = fraction((1.32f - t) / .24f)
                    alpha = fraction(t / .11f) * fade
                    scaleX = .83f + .17f * easeOut(arrive) + .055f * sin(PI.toFloat() * arrive)
                    scaleY = scaleX
                    translationY = (19 * (1 - easeOut(arrive)) - 14 * (1 - fade)).dp.toPx()
                }
                .shadow(22.dp, round(30))
                .background(
                    Brush.verticalGradient(listOf(rgb(0x253b53), rgb(0x151c30))),
                    round(30),
                ),
            horizontalAlignment = Alignment.CenterHorizontally,
            verticalArrangement = Arrangement.Center,
        ) {
            Box(
                Modifier.size(62.dp)
                    .graphicsLayer {
                        val p = fraction((t - .04f) / .31f)
                        rotationZ = -18 * (1 - p)
                        scaleX = .3f + .7f * easeOut(p) + .17f * sin(PI.toFloat() * p)
                        scaleY = scaleX
                    }
                    .background(rgb(0x53edbc).copy(.17f), CircleShape),
                contentAlignment = Alignment.Center,
            ) {
                Box(
                    Modifier.size(50.dp).background(rgb(0x61e4b4), CircleShape),
                    contentAlignment = Alignment.Center,
                ) {
                    Glyph("Check", 27, rgb(0x102f30))
                }
            }
            Gap(8)
            FitLabel(if (message == "已记一笔") "又记了一笔！" else message, 19, Color.White, Heavy)
        }
        if (level.full)
            Canvas(Modifier.fillMaxSize()) {
                for (i in 0..27) {
                    val dt = max(0f, t - .13f - .012f * (i % 6))
                    val a = i * 2.39996323f
                    val vx =
                        cos(a) * min(size.width / density * .52f, 218f) * (1.22f + .12f * (i % 5))
                    val vy = sin(a) * 128 - 135 - 17 * (i % 8)
                    val pos =
                        Offset(
                            center.x + (cos(a) * 28 + vx * dt / (1 + .6f * dt)) * density,
                            size.height * .385f + (vy * dt + 255 * dt * dt - 9) * density,
                        )
                    val fade =
                        fraction(dt * 13) *
                            fraction((1.05f + .04f * (i % 4) - dt) * 3.4f) *
                            fraction((1.32f - t) / .24f)
                    rotate(a * 57 + dt * if (i % 2 == 0) 436 else -355, pos) {
                        val width = (.45f + .55f * abs(cos(a + dt * 8))) * 6.dp.toPx()
                        drawRoundRect(
                            palette[i % 6],
                            pos,
                            Size(width, if (i % 3 == 0) 8.dp.toPx() else 12.dp.toPx()),
                            CornerRadius(2.dp.toPx()),
                            alpha = fade,
                        )
                    }
                }
            }
    }
}
