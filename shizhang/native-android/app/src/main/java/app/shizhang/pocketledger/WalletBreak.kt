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
import androidx.compose.ui.graphics.layer.drawLayer
import androidx.compose.ui.input.pointer.*
import androidx.compose.ui.layout.*
import androidx.compose.ui.platform.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.unit.*
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*

private fun noise(i: Int, salt: Int): Float {
    var n = 0x9e3779b9.toInt() * (i + 1) + salt * 0x85ebca6b.toInt()
    n = (n xor (n ushr 16)) * 0x7feb352d
    n = (n xor (n ushr 15)) * 0x846ca68b.toInt()
    return ((n xor (n ushr 16)) and 65535) / 65535f
}

private fun seed(i: Int) =
    Offset(
        (i % 9 + .06f + .88f * noise(i, 0)) * PassRatio / 9,
        (i / 9 + .06f + .88f * noise(i, 1)) / 5,
    )

internal fun shardPolygon(index: Int): List<Offset> {
    var points = listOf(Offset.Zero, Offset(PassRatio, 0f), Offset(PassRatio, 1f), Offset(0f, 1f))
    val origin = seed(index)
    for (i in 0..44) {
        if (i == index) continue
        val other = seed(i)
        val delta = other - origin
        val mid = (origin + other) * .5f
        fun dist(p: Offset) = (p.x - mid.x) * delta.x + (p.y - mid.y) * delta.y
        var a = points.last()
        var d = dist(a)
        val next = ArrayList<Offset>()
        for (b in points) {
            val e = dist(b)
            if ((d <= 0) != (e <= 0)) next += a + (b - a) * (d / (d - e))
            if (e <= 0) next += b
            a = b
            d = e
        }
        points = next
    }
    return points
}

@Composable
internal fun Modifier.shatter(time: () -> Float): Modifier {
    val copy = rememberGraphicsLayer()
    return drawWithCache {
        val h = size.height
        val paths =
            List(45) { i ->
                Path().apply {
                    shardPolygon(i).forEachIndexed { j, p ->
                        if (j == 0) moveTo(p.x * h, p.y * h) else lineTo(p.x * h, p.y * h)
                    }
                    close()
                }
            }
        onDrawWithContent {
            copy.record { this@onDrawWithContent.drawContent() }
            val seconds = time() * .57f
            for (i in paths.indices) {
                val point = seed(i)
                val dx = point.x - PassRatio * .5f
                val dy = point.y - 1
                val t = max(0f, seconds - min(.088f, abs(dx) * .041f + abs(dy) * .063f))
                val life = .32f + .154f * noise(i, 6)
                if (t >= life) continue
                val x = h * t * (dx * .98f + (noise(i, 2) - .5f) * 1.65f)
                val y = h * t * (dy * .93f - .55f - noise(i, 3) * .99f + 7.4f * t)
                val spin = t * (noise(i, 4) - .5f) * 630f
                val tilt = cos(t * (noise(i, 5) - .5f) * 15f)
                val origin = point * h
                withTransform({
                    translate(x, y)
                    rotate(spin, origin)
                    scale(1f, tilt, origin)
                }) {
                    clipPath(paths[i]) {
                        val alpha = 1 - phase(t, life * .38f, life)
                        drawContext.canvas.saveLayer(
                            paths[i].getBounds(),
                            Paint().apply { this.alpha = alpha },
                        )
                        drawLayer(copy)
                        drawContext.canvas.restore()
                    }
                }
            }
        }
    }
}
