package app.shizhang.pocketledger

import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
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
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.*
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*

internal data class EntryMetrics(
    val width: Float,
    val height: Float,
    val transfer: Boolean = false,
) {
    private val spare = (height - 512).coerceAtLeast(0f)
    val margin = Design.inset.value.toInt()
    val head = 44 + min(26, (spare * .095f).roundToInt())
    val toolGap = 2 + min(7, (spare * .05f).roundToInt())
    val meta = 36 + min(10, (spare * .055f).roundToInt())
    val gap = 5 + min(7, (spare * .04f).roundToInt())
    val keyGap = 4 + min(4, (spare * .018f).roundToInt())
    val keyHeight = 42 + min(16f, floor(spare * .065f))
    val keys = keyHeight * 4 + 3 * keyGap
    private val frame = head + 44 + toolGap + 2 * (meta + gap)
    val grid = max(if (transfer) 160f else 116f, height - frame - keys)
    val metaEnd = frame + grid - gap
    val end = frame + grid + keys
    val selector = min(90f, 74 + (width - 2 * margin - 288) * .15f)
}

internal class EntryLift {
    private var lift = 0f

    fun update(metaEnd: Float, viewport: Float, ime: Float, focused: Boolean): Float? {
        val next = if (focused && ime > .5f) max(0f, metaEnd + 9 - (viewport - ime)) else 0f
        if (next == 0f && lift == 0f || next > 0f && abs(next - lift) <= .5f) return null
        lift = next
        return lift
    }
}

internal fun categoryColumns(count: Int, rows: Int) =
    if (count + 1 <= 4 * rows && ((count + 1) % 4 == 0 || count in 12..15)) 4 else 5

internal fun currencyAliases(k: String) =
    when (k) {
        "USD" -> "美金"
        "CNY" -> "rmb 元 人民币"
        "HKD" -> "港元 香港"
        "JPY" -> "日币 日圆"
        "AUD" -> "澳大利亚元 澳币"
        "MYR" -> "林吉特 马币"
        "SGD" -> "新币 新元"
        "KRW" -> "韩币"
        "TWD" -> "台币 台湾"
        "MOP" -> "澳门币 葡币"
        "CAD" -> "加元"
        "NZD" -> "纽元 纽币"
        else -> ""
    }

internal data class PhotoDraft(
    val items: List<String>,
    val staged: MutableMap<String, ByteArray>,
    val done: (List<String>) -> Unit,
)

@Composable
internal fun PhotoGrid(spec: PhotoDraft) {
    val s = rz
    val page = LocalRoute.current
    val context = LocalContext.current
    var items by rememberPage("items") { mutableStateOf(spec.items) }
    val staged = rememberPage("staged") { spec.staged.toMutableMap() }
    val pick =
        rememberLauncherForActivityResult(ActivityResultContracts.GetMultipleContents()) { uris ->
            if (uris.isNotEmpty())
                s.runJob({
                    uris.take((9 - items.size).coerceAtLeast(0)).map {
                        uuid() to compressPicture(context, it)
                    }
                }) {
                    staged.putAll(it)
                    items = items + it.map { pair -> pair.first }
                }
        }
    SheetPage(
        "账单图片",
        "完成",
        {
            s.completeSheet(page) {
                spec.staged.clear()
                spec.staged.putAll(staged.filterKeys { it in items })
                spec.done(items)
            }
        },
    ) {
        for (line in
            (items.indices.toList() + if (items.size < 9) listOf(-1) else emptyList()).chunked(3)) {
            Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                for (i in line) Box(
                    Modifier.weight(1f).aspectRatio(1f).clip(round(14)).background(pal.soft)
                ) {
                    if (i < 0)
                        IconTap(
                            "ImagePlus",
                            "添加图片",
                            Modifier.align(Alignment.Center),
                            pal.tint,
                            25,
                        ) {
                            pick.launch("image/*")
                        }
                    else {
                        ArtPicture(
                            items[i],
                            Modifier.fillMaxSize().hit("查看图片") {
                                s.open("picture", items[i], staged[items[i]])
                            },
                            true,
                            bytes = staged[items[i]],
                        )
                        IconTap(
                            "X",
                            "移除图片",
                            Modifier.align(Alignment.TopEnd),
                            Color.White,
                            16,
                            Color.Black.copy(.46f),
                        ) {
                            items = items.filterIndexed { j, _ -> j != i }
                        }
                    }
                }
                repeat(3 - line.size) { Spacer(Modifier.weight(1f)) }
            }
            Gap(10)
        }
    }
}

@Composable
internal fun ManageChoice(
    name: String,
    mark: String,
    selected: Boolean,
    canDelete: Boolean,
    edit: () -> Unit,
    remove: () -> Unit,
    pick: () -> Unit,
) {
    val level = motion
    val scope = rememberCoroutineScope()
    val offset = remember { Animatable(0f) }
    var drag by remember { mutableStateOf<Float?>(null) }
    val span = if (canDelete) 139f else 72f
    val d = LocalDensity.current.density
    val shown = drag ?: offset.value
    fun settle(end: Float) {
        val from = shown
        drag = null
        scope.launch {
            offset.snapTo(from)
            offset.animateTo(end, level.spec(Motion.settle))
        }
    }
    Box(
        Modifier.fillMaxWidth()
            .height(Design.form)
            .reserveReturn(edgeAllowed = true)
            .clipToBounds()
            .pointerInput(name, canDelete) {
                detectHorizontalDragGestures(
                    onDragStart = { drag = offset.value },
                    onDragCancel = { settle(0f) },
                    onDragEnd = {
                        val travel = drag ?: 0f
                        if (canDelete && travel >= max(span + 48, size.width / d * .65f)) {
                            settle(0f)
                            remove()
                        } else settle(if (travel > span * .43f) span else 0f)
                    },
                ) { p, dx ->
                    p.consume()
                    drag = ((drag ?: 0f) - dx / d).coerceIn(0f, size.width / d)
                }
            }
    ) {
        Row(
            Modifier.fillMaxSize()
                .hit { if (shown > 0) settle(0f) else pick() }
                .padding(start = 14.dp, end = (14 + min(shown, span)).dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Tile(mark, 34)
            Space(12)
            T(name, 16, if (selected) pal.tint else pal.ink, Medium, Modifier.weight(1f))
            if (selected && shown < 20) Glyph("CircleCheck", 19, pal.tint)
        }
        Row(
            Modifier.align(Alignment.CenterEnd)
                .width(span.dp)
                .offset(x = (span - min(shown, span)).dp),
            horizontalArrangement = Arrangement.spacedBy(6.dp),
        ) {
            FitLabel(
                "改名",
                15,
                pal.tint,
                Semi,
                Modifier.width(60.dp)
                    .background(pal.soft, round(14))
                    .hit(style = PressStyle.Key) {
                        settle(0f)
                        edit()
                    }
                    .padding(vertical = 12.dp),
                TextAlign.Center,
            )
            if (canDelete)
                FitLabel(
                    "移出",
                    15,
                    pal.red,
                    Semi,
                    Modifier.width(60.dp)
                        .background(pal.red.copy(.1f), round(14))
                        .hit(style = PressStyle.Key) {
                            settle(0f)
                            remove()
                        }
                        .padding(vertical = 12.dp),
                    TextAlign.Center,
                )
        }
    }
}
