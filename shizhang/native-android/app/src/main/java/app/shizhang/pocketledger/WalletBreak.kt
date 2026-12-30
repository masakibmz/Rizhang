package app.shizhang.pocketledger

import android.graphics.Bitmap
import androidx.core.graphics.scale
import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.border
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.shadow
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.IntSize
import kotlin.math.*
import kotlinx.coroutines.*

internal enum class WalletDrop { Idle, Ready, Contact, Removing }

internal fun dropColors(dark: Boolean, hot: Boolean) = when {
    hot -> 0x94223b to 0xffffff
    dark -> 0x3a1820 to 0xff9aa8
    else -> 0xffdfe3 to 0x902138
}

@Composable
internal fun WalletDropBar(mode: WalletDrop, modifier: Modifier) {
    val hot = mode != WalletDrop.Ready
    val dark = pal.dark
    val (background, text) = dropColors(dark, hot)
    val color = key(dark) { animateColorAsState(rgb(background), motion.spec(Motion.fade), label="移出区域").value }
    val ink = rgb(text)
    Row(modifier.fillMaxWidth().height(64.dp).shadow(14.dp,round(32))
        .background(color,round(32)).border(1.dp, rgb(dropColors(dark, false).second).copy(.4f), round(32))
        .semantics { liveRegion = LiveRegionMode.Polite },
        verticalAlignment=Alignment.CenterVertically, horizontalArrangement=Arrangement.Center) {
        Box(Modifier.size(36.dp).graphicsLayer { scaleX = if (hot) 1.1f else 1f; scaleY = scaleX }
            .background(ink.copy(if (hot) .2f else .14f), round(18)), contentAlignment = Alignment.Center) {
            Glyph("Trash2", 19, ink)
        }
        Space(8)
        Column(Modifier.width(148.dp), horizontalAlignment=Alignment.CenterHorizontally) {
            T(when(mode) {
                WalletDrop.Contact -> "松开移出钱包"
                WalletDrop.Removing -> "正在移出"
                else -> "拖到这里移出钱包"
            },16,ink,Semi)
            T(when(mode) {
                WalletDrop.Contact -> "移开可取消"
                WalletDrop.Removing -> "历史账单保留"
                else -> "卡片边缘碰到即可"
            },13,ink)
        }
    }
}

// trayY is measured from the same bottom inset as the rendered capsule.
internal fun StackPose.touchesTray(width: Float, room: Float, mini: Boolean, trayY: Float = room + 46f): Boolean {
    val halfLine = (width * .5f + 2 - 32).coerceAtLeast(0f)
    val radius = 22f
    val rx = width * .5f - radius
    val ry = width * .5f / PassRatio - radius
    val matrix = CardProjection(this, width / PassRatio)
    // Test the projected rounded perimeter against the horizontal capsule.
    var previous = Offset.Zero
    for (n in 0..28) {
        val quadrant = n%28/7
        val theta = (quadrant+(n%7)/6f)*PI.toFloat()*.5f
        val x = (if(quadrant==0 || quadrant==3) rx else -rx)+radius*cos(theta)
        val h = (if(quadrant<2) ry else -ry)+radius*sin(theta)
        val point = matrix.project(x, h) + Offset(dx, y - trayY)
        if (point.y*point.y+max(0f,abs(point.x)-halfLine).pow(2)<=32.25f*32.25f) return true
        if (n>0) {
            val delta=point-previous
            if ((point.y>0)!=(previous.y>0)&&abs(previous.x-previous.y*delta.x/delta.y)<=halfLine)return true
            for (side in -1..1 step 2) {
                val a=previous-Offset(side*halfLine,0f)
                val t=fraction(-(a.x*delta.x+a.y*delta.y)/max(.001f,delta.getDistanceSquared()))
                if((a+delta*t).getDistanceSquared()<=32.25f*32.25f)return true
            }
        }
        previous=point
    }
    return false
}

private fun noise(i: Int, salt: Int): Float {
    var n = 0x9e3779b9.toInt() * (i + 1) + salt * 0x85ebca6b.toInt()
    n = (n xor (n ushr 16)) * 0x7feb352d
    n = (n xor (n ushr 15)) * 0x846ca68b.toInt()
    return ((n xor (n ushr 16)) and 65535) / 65535f
}

internal fun dustEdge(x:Float)=sin(x*.043f)*.036f+sin(x*.124f)*.018f+cos(x*.66f)*.014f
internal class WalletGrain(val i:Int,w:Float) {
    val x=((i%108+.5f)/108-.5f)*w
    val y=(i/108+.5f)/67
    val start=min(.59f,fraction((1-y+dustEdge(x)+noise(i,0)*.05f)*.54f))
    val life=.23f+noise(i,1)*.18f
    val dx=(noise(i,2)-.5f)*154+x*.16f
    val dy=12+noise(i,3)*105
    val side=(.45f+.79f*noise(i,4))*w/108
}

// Snapshot only the lifted pass, while it is still part of the old book.
internal class WalletDust(
    val face: ImageBitmap, val colors: IntArray, val width: Float, val pose: StackPose,
    val oldNames: List<String>, val oldFront: Int, val oldScroll: Float,
) {
    val buckets = Array(24) { mutableListOf<WalletGrain>() }
    init {
        for (i in colors.indices) {
            if (colors[i] ushr 24 < 32) continue
            val g = WalletGrain(i, width)
            for (bucket in (g.start * 24).toInt()..min(23, ((g.start + g.life) * 24).toInt()))
                buckets[bucket].add(g)
        }
    }
    var progress by mutableFloatStateOf(0f)
}

internal suspend fun walletDust(image:ImageBitmap,full:Float,pose:StackPose,
    names:List<String>,front:Int,scroll:Float):WalletDust = withContext(Dispatchers.Default) {
    val raw=image.asAndroidBitmap().copy(Bitmap.Config.ARGB_8888,false)
    val sample=raw.scale(108,67,true)
    val colors=IntArray(108*67)
    sample.getPixels(colors,0,108,0,0,108,67)
    if(sample!==raw)sample.recycle()
    WalletDust(raw.asImageBitmap(),colors,full*pose.scale,pose.copy(scale=1f),names,front,scroll)
}

@Composable
internal fun WalletDustOverlay(dust: WalletDust) {
    val s=rz
    val level=motion
    LaunchedEffect(dust,s.foreground,level) {
        if(s.foreground&&level.full)frames(900){dust.progress=it}
        if(s.removal===dust){s.removal=null;s.drop=WalletDrop.Idle}
    }
    val outline=remember(dust){ Path() }
    Canvas(Modifier.fillMaxSize()) {
        val t=dust.progress
        val w=dust.width
        val h=w/PassRatio
        val cx=size.width*.5f+dust.pose.dx.dp.toPx()
        val cy=dust.pose.y.dp.toPx()
        val d=density
        withTransform({
            translate(cx,cy)
            rotate(dust.pose.roll*57.29578f,Offset.Zero)
            scale(cos(dust.pose.yaw),cos(dust.pose.pitch),Offset.Zero)
        }){
            if(t<.62f){
                outline.reset()
                outline.moveTo(-w*.5f*d,-h*.5f*d)
                outline.lineTo(w*.5f*d,-h*.5f*d)
                for(i in 108 downTo 0){
                    val x=(i/108f-.5f)*w
                    outline.lineTo(x*d,(fraction(1-t/.54f+dustEdge(x)+.028f)-.5f)*h*d)
                }
                outline.close()
                clipPath(outline){
                    drawImage(dust.face,dstOffset=androidx.compose.ui.unit.IntOffset((-w*.5f*d).roundToInt(),(-h*.5f*d).roundToInt()),
                        dstSize=IntSize((w*d).roundToInt(),(h*d).roundToInt()))
                }
            }
            for (g in dust.buckets[(t * 24).toInt().coerceIn(0, 23)]) {
                val f=(t-g.start)/g.life
                if(f<=0||f>=1)continue
                val x=g.x+g.dx*f*(1-.24f*f)
                val y=(g.y-.5f)*h+g.dy*f+156*f*f
                val side=g.side*(1-.92f*f*f)*d
                drawRect(Color(dust.colors[g.i]),Offset(x*d-side/2,y*d-side/2),Size(side,side),fraction(1.48f-1.54f*f))
            }
        }
    }
}
