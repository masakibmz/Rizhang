package app.shizhang.pocketledger

import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Rect
import androidx.compose.ui.graphics.*
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.unit.dp
import kotlin.math.*

internal const val CardFlight = 1.24f
internal const val CardContact = CardFlight * .916f
internal const val CardArrivalEnd = CardContact + .410f

// Source and target are measured in root dp, independently of sheet or grid scroll.
internal class WalletArrival(val name: String, val source: Rect, val page: Route, val old: List<String>) {
    var time by mutableFloatStateOf(0f)
    var destination by mutableStateOf<Rect?>(null)
    var grid by mutableStateOf(false)
    var priorFront = 0
    var priorScroll = 0f
}

internal fun arrivalPose(source: Rect, target: Rect, width: Float, height: Float, grid: Boolean, seconds: Float): StackPose {
    val t = fraction(seconds / CardFlight)
    val grow = phase(t, 0f, .49f)
    val land = phase(t, .535f, .92f)
    val air = 1 - phase(t, .68f, .92f)
    val wave = sin(PI.toFloat() * t)
    val hit = sin(PI.toFloat() * phase(t, .916f, 1f))
    val mid = height * if (grid) .405f else .434f
    val maxWidth = width - 18
    return StackPose(
        dx = (source.center.x - width / 2) * (1 - grow) + (target.center.x - width / 2) * land,
        y = mix(source.center.y, mid, grow) + (target.center.y - mid) * land -
            8 * wave * air + hit * if (grid) 4f else 1.45f,
        scale = (mix(source.width, maxWidth, grow) + (target.width - maxWidth) * land) / maxWidth *
            (1 - hit * if (grid) .019f else .0015f),
        pitch = -.085f * sin(2 * PI.toFloat() * t) * air,
        yaw = 2 * PI.toFloat() * turnSpin(t),
        lift = air * wave,
    )
}

// The same surface impulse as the demo. Sample each card face so the nearby
// edge receives the force first, including sideways torque in the next column.
internal fun gridImpact(p: StackPose, origin: StackPose, w: Float, gap: Float, elapsed: Float): StackPose {
    if (elapsed < 0 || elapsed >= .405f) return p
    val h = w / PassRatio
    val span = 2 * w + gap
    val sx = p.dx - origin.dx
    val sy = p.y - origin.y
    val distance = hypot(sx / (w + gap), sy / (h + gap))
    val t = elapsed - ((distance - 1) * .03f).coerceIn(0f, .064f) + .008f
    if (t <= 0 || t >= .34f) return p
    val first = hypot(if (sx == 0f) w / 12 else sx - w * 5 / 12, if (sy == 0f) h / 8 else sy - h * 3 / 8)
    val tail = 1 - phase(t, .214f, .339f)
    var x = 0f
    var y = 0f
    var z = 0f
    var pitch = 0f
    var yaw = 0f
    var roll = 0f
    for (row in 0..3) for (col in 0..5) {
        val rx = ((col + .5f) / 6 - .5f) * w
        val ry = ((row + .5f) / 4 - .5f) * h
        val d = hypot(sx + rx, sy + ry)
        val dt = t - (d - first) / max(3650f, span * 13)
        if (dt <= 0 || d <= 0) continue
        val damp = exp(-d / (1.23f * span) - 16.8f * dt) * tail / 24
        val shift = damp * 735 * sin(34 * dt) / 34
        val push = damp * 1810
        x += (sx + rx) * shift / d
        y += (sy + ry) * shift / d
        z += push * sin(38 * dt) / 38
        pitch += 12 * ry * push * sin(41 * dt) / (41 * h * h)
        yaw -= 12 * rx * push * sin(35 * dt) / (35 * w * w)
        roll += 12 * (rx * sy - ry * sx) * shift / d / (w*w + h*h)
    }
    return p.copy(dx=p.dx+x, y=p.y+y, scale=p.scale*660/(660-z.coerceIn(-24f,24f)),
        pitch=pitch.coerceIn(-.24f,.24f), yaw=yaw.coerceIn(-.24f,.24f), roll=roll.coerceIn(-.069f,.069f))
}

@Composable
internal fun WalletArrivalOverlay(flight: WalletArrival) {
    val s = rz
    val view = LocalView.current
    val level = motion
    LaunchedEffect(flight, level, s.foreground, s.tab) {
        if (!level.full || !s.foreground || s.tab != 4) {
            flight.time = CardArrivalEnd
            s.arrival = null
            return@LaunchedEffect
        }
        // Wait for the real destination, including the first card of an empty wallet.
        repeat(4) { if (flight.destination == null) withFrameNanos {} }
        var landed = false
        frames((1000 * CardArrivalEnd).roundToInt()) {
            flight.time = it * CardArrivalEnd
            if (!landed && flight.time >= CardContact) {
                landed = true
                view.pulse()
                s.sounds.play(2, s.book)
            }
        }
        if (s.arrival === flight) s.arrival = null
    }
    val target = flight.destination ?: return
    val inFlight by remember(flight) { derivedStateOf { flight.time < CardFlight } }
    if (!inFlight) return
    BoxWithConstraints(Modifier.fillMaxSize().pointerInput(flight) { detectTapGestures {} }) {
        val width = maxWidth.value
        val height = maxHeight.value
        val pose = remember(flight,target,width,height) {
            derivedStateOf { arrivalPose(flight.source,target,width,height,flight.grid,flight.time) }
        }
        val back by remember(pose) { derivedStateOf { cos(pose.value.yaw)<0 } }
        val mini by remember(flight) { derivedStateOf { flight.grid && flight.time >= CardFlight*.5f } }
        val size = if (mini) target.width else width-18
        Box(Modifier.align(Alignment.TopCenter).width(size.dp).aspectRatio(PassRatio).graphicsLayer {
            val p = pose.value
            applyPose(p.copy(scale=p.scale*(width-18)/size))
            if (back) rotationY += 180f
            shadowElevation=(5+12*p.lift).dp.toPx()
            shape=round(if(mini) 16 else 22)
            clip=true
        }) {
            if(back) {
                Box(Modifier.fillMaxSize().background(rgb(0x253853))) {
                    Box(Modifier.fillMaxWidth().padding(top=(size*.08f).dp).height((size*.13f).dp).background(Color.Black.copy(.76f)))
                    Box(Modifier.fillMaxWidth(.82f).padding(start=(size*.10f).dp,top=(size*.27f).dp)
                        .height((size*.09f).dp).background(Color.White.copy(.84f),round(3)))
                }
            } else {
                Pass(flight.name,Modifier.fillMaxWidth(),mini=mini,outerShadow=true)
                Box(Modifier.fillMaxSize().glint { pose.value })
            }
        }
    }
}
