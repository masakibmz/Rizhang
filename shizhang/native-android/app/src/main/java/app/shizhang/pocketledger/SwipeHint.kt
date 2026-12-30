package app.shizhang.pocketledger

import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.semantics.LiveRegionMode
import androidx.compose.ui.semantics.liveRegion
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.delay

internal enum class SwipeHint(val key: String, val icon: String, val text: String) {
    Receipt("receiptSwipeSeen", "ChevronsUpDown", "上下滑动，切换凭证"),
    Card("cardSwipeSeen", "ArrowLeftRight", "滑动切换卡片，长按拖动排序"),
}

internal class SwipeHintState(val kind: SwipeHint, seen: Boolean) {
    var finished by mutableStateOf(seen)
        private set

    var showing by mutableStateOf(false)
        private set

    var alpha by mutableFloatStateOf(0f)
        private set

    var nudge by mutableFloatStateOf(0f)
        private set

    fun dismiss() {
        finished = true
        showing = false
        nudge = 0f
        alpha = 0f
    }

    fun enter(progress: Float, level: Movement) {
        if (finished) return
        showing = true
        alpha = if (level == Movement.Off) 1f else phase(progress, 0f, .2f)
        nudge = if (level.full) phase(progress, .12f, .5f) * (1f - phase(progress, .5f, 1f)) else 0f
    }

    fun exit(progress: Float) {
        if (!finished) alpha = 1f - progress
    }
}

@Composable
internal fun rememberSwipeHint(kind: SwipeHint, count: Int, active: Boolean): SwipeHintState {
    val s = rz
    val level = motion
    val multiple = count >= 2
    val hint = remember(s, kind, multiple) { SwipeHintState(kind, s.hintSeen(kind)) }
    val ready =
        !hint.finished &&
            multiple &&
            active &&
            s.foreground &&
            !s.busy &&
            s.navigation.layers.isEmpty() &&
            s.banner == null &&
            s.pendingRoute.isBlank()
    LaunchedEffect(hint, ready, level) {
        if (!ready) return@LaunchedEffect
        // Skip transient pages during a swipe, a save or a quick tab change.
        delay(350)
        if (hint.finished || s.hintSeen(kind)) return@LaunchedEffect
        val enter = level.ms(840)
        val exit = level.ms(220)
        try {
            s.markHintSeen(kind)
            frames(enter) { hint.enter(it, level) }
            delay((3000 - enter - exit).toLong())
            frames(exit) { hint.exit(it) }
        } finally {
            hint.dismiss()
        }
    }
    return hint
}

@Composable
internal fun SwipeHintLabel(hint: SwipeHintState, modifier: Modifier) {
    if (!hint.showing) return
    val c = pal
    Row(
        modifier
            .graphicsLayer { alpha = hint.alpha }
            .background(c.ink.copy(.94f), CircleShape)
            .padding(horizontal = 12.dp, vertical = 3.dp)
            .semantics { liveRegion = LiveRegionMode.Polite },
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(5.dp),
    ) {
        Glyph(hint.kind.icon, 15, c.paper)
        FitLabel(hint.kind.text, 13, c.paper, Medium, Modifier.weight(1f, false))
    }
}
