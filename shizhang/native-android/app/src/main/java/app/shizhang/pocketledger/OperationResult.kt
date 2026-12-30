package app.shizhang.pocketledger

import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.tween
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.*
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.semantics.*
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.delay

@Composable
internal fun OperationResult(message: Banner, modifier: Modifier) {
    val s = rz
    val b = bk
    val level = motion
    val view = LocalView.current
    val enabled = !b.raw.flag("muteSaveFeedback")
    val value = message.receipt?.takeIf { enabled }
    val enter = remember { Animatable(if (level.full) 0f else 1f) }
    LaunchedEffect(message.id) {
        if (message.undo != null && enabled)
            view.pulse(Pulse.Save)
        enter.animateTo(1f, level.spec(Motion.tap))
        delay(if (message.undo == null) 2600 else 5000)
        enter.animateTo(0f, level.spec(Motion.fade))
        if (s.banner === message) s.banner = null
    }
    Row(
        modifier.widthIn(max = 436.dp)
            .graphicsLayer { alpha = enter.value; translationY = (1 - enter.value) * 9.dp.toPx() }
            .shadow(7.dp, round(18)).clip(round(18)).background(pal.paper)
            .semantics { liveRegion = LiveRegionMode.Polite }
            .padding(start = 15.dp, end = 10.dp, top = 6.dp, bottom = 6.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        if (value != null) {
            Tile(value.label, 38, value.category)
            Space(12)
            Column(Modifier.weight(1f)) {
                val sign = if (b.hidden || value.move) "" else if (value.credit) "+" else "−"
                FitLabel(b.label(value) + "  " + sign + money(value.amount, b.hidden), 16, pal.ink, Semi)
                val result = when {
                message.text.startsWith("已取回") -> message.text
                message.text == "修改已保存" -> "已修改"
                else -> "已记" + value.type
            }
                T(result + " · " + value.accountText(b), 13, pal.muted)
            }
        } else {
            T(message.text, 15, pal.ink, Medium,
                Modifier.weight(1f, false).padding(horizontal = 5.dp, vertical = 8.dp), lines = 3)
        }
        if (message.undo != null) {
            Space(10)
            Box(Modifier.width(Design.stroke).height(25.dp).background(pal.line))
            val undoTitle = when (message.text) {
                "已取回差额并记还款" -> "撤销还款和取回"
                "已取回差额并记账" -> "撤销记账和取回"
                else -> "撤销"
            }
            Box(Modifier.width(if (undoTitle == "撤销") 62.dp else 112.dp).height(48.dp).hit(undoTitle) {
                if (s.banner === message && !s.busy) {
                    s.banner = null
                    message.undo.invoke()
                }
            },contentAlignment=Alignment.Center) {
                FitLabel(undoTitle, 15, pal.tint, Semi)
            }
        }
    }
}
