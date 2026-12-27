package app.shizhang.pocketledger

import androidx.compose.animation.*
import androidx.compose.animation.core.*
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.shape.*
import androidx.compose.foundation.text.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.*
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.platform.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.input.*
import androidx.compose.ui.text.style.*
import androidx.compose.ui.unit.*
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*
import org.json.JSONObject

fun RzState.typeName(type: Int) =
    library.optJSONArray("accountTypes")?.optJSONArray(type)?.optString(0) ?: "账户"

fun RzState.badge(key: String, spec: JSONObject = book.wallet.dict(key)): String =
    spec.str("issuer").ifBlank {
        library.strings("bankNames").firstOrNull { key.contains(it) } ?: standard(key)
    }

data class CoverPick(
    val key: String,
    val title: String,
    val spec: JSONObject,
    val amount: Long?,
    val apply: (JSONObject) -> Unit,
)

@Composable
fun WalletScreen() {
    val s = rz
    val b = bk
    val names = b.cards
    val compactWindow = LocalConfiguration.current.screenHeightDp < 715
    var grid by rememberSaveable { mutableStateOf(false) }
    var frontName by rememberSaveable { mutableStateOf("") }
    val first = names.indexOf(frontName).coerceAtLeast(0)
    val gridScroll = rememberLazyListState()
    val balances = b.knownBalances()
    val assets = balances.filter { it > 0 }.sum()
    val liabilities = -balances.filter { it < 0 }.sum()
    val credit = b.accounts.filter { b.isCredit(it) }
    val warning =
        credit.count { k ->
            b.cycles(k).any { it.remaining > 0 && it.due <= LocalDate.now().plusDays(3) }
        }
    val totalAvailable =
        b.accounts.filter { !b.isCredit(it) && it !in b.excluded }.mapNotNull { b.funds(it) }.sum()
    Column(Modifier.fillMaxSize()) {
        Header("钱包", showDay = false)
        Column(Modifier.padding(horizontal = 19.dp).fillMaxWidth().weight(1f)) {
            CardBox(
                Modifier.shadow(
                        7.dp,
                        round(22),
                        spotColor = pal.ink.copy(.13f),
                        ambientColor = Color.Transparent,
                    )
                    .hit("净资产走势") { s.open("worth") }
            ) {
                Row(
                    Modifier.padding(start = 17.dp, end = 10.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    T("净资产", 14, pal.muted, Medium)
                    Space(5)
                    Glyph("ChartSpline", 16, pal.tint)
                    IconTap(
                        if (b.hidden) "EyeOff" else "Eye",
                        if (b.hidden) "显示金额" else "隐藏金额",
                        ink = pal.muted,
                        size = 18,
                    ) {
                        s.setHidden()
                    }
                    Spacer(Modifier.weight(1f))
                    Row(
                        Modifier.height(44.dp).hit("存钱") { s.open("goals") },
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        AmountText(
                            if (b.goals.isEmpty()) "存钱"
                            else "存钱 " + money(b.journal.sumOf { it.long("delta") }, b.hidden),
                            14,
                            pal.tint,
                            Semi,
                            Modifier.weight(1f, false),
                        )
                        Glyph("ChevronRight", 17, pal.tint)
                    }
                }
                if (balances.isEmpty())
                    T(
                        if (names.isEmpty()) "暂无计入账户" else "待填写余额",
                        22,
                        pal.muted,
                        Bold,
                        Modifier.padding(start = 17.dp, bottom = 12.dp),
                    )
                else
                    Amount(
                        assets - liabilities,
                        if (compactWindow) 29 else 36,
                        pal.ink,
                        Modifier.padding(start = 17.dp, end = 17.dp, bottom = 8.dp),
                    )
                Line()
                Row(
                    Modifier.fillMaxWidth()
                        .padding(horizontal = 17.dp, vertical = if (compactWindow) 7.dp else 12.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    for (i in 0..1) {
                        if (i == 1) {
                            Box(Modifier.width(.7.dp).height(52.dp).background(pal.line))
                            Space(14)
                        }
                        Column(Modifier.weight(1f).padding(end = if (i == 0) 6.dp else 0.dp)) {
                            FitLabel(if (i == 0) "总资产" else "总负债", 13, pal.muted, Medium)
                            Gap(2)
                            if (balances.isEmpty()) T("—", 20, pal.muted, Bold)
                            else
                                Amount(
                                    if (i == 0) assets else liabilities,
                                    20,
                                    if (i == 1 && liabilities != 0L) pal.expense else pal.ink,
                                )
                            Gap(2)
                            if (!compactWindow)
                                AmountText(
                                    if (i == 0)
                                        if (balances.isEmpty()) "计入 0 个账户"
                                        else "可支配 " + money(totalAvailable, b.hidden)
                                    else if (warning > 0) "$warning 个账户临期或逾期"
                                    else "${credit.size} 个信用账户",
                                    12,
                                    if (i == 1 && warning > 0) pal.tint else pal.muted,
                                    Medium,
                                )
                        }
                    }
                }
            }
            Row(
                Modifier.fillMaxWidth().height(if (compactWindow) 54.dp else 68.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Row(
                    Modifier.weight(1f).height(48.dp).hit("管理账户") { s.open("accounts") },
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    T("我的账户", 19, pal.ink, Bold)
                    Glyph("ChevronRight", 16, pal.muted)
                    Space(6)
                    T("${names.size} 个", 14, pal.muted)
                }
                if (names.size > 1)
                    IconTap(
                        if (grid) "Layers" else "LayoutGrid",
                        if (grid) "收拢卡片" else "展开全部账户",
                        size = 21,
                    ) {
                        grid = !grid
                    }
                Space(8)
                IconTap("Plus", "新建账户", size = 26) { s.open("account") }
            }
            when {
                names.isEmpty() ->
                    Placeholder(
                        if (b.hiddenCards.isEmpty()) "还没有账户" else "所有卡片已隐藏",
                        if (b.hiddenCards.isEmpty()) "添加账户后，在这里查看余额与流水" else "在账户管理中恢复显示",
                        "Wallet",
                        if (b.hiddenCards.isEmpty()) "＋ 新建账户" else "管理账户",
                    ) {
                        s.open(if (b.hiddenCards.isEmpty()) "account" else "accounts")
                    }
                grid ->
                    LazyColumn(
                        Modifier.fillMaxSize(),
                        state = gridScroll,
                        contentPadding =
                            PaddingValues(
                                bottom =
                                    92.dp +
                                        WindowInsets.navigationBars
                                            .asPaddingValues()
                                            .calculateBottomPadding()
                            ),
                        verticalArrangement = Arrangement.spacedBy(12.dp),
                    ) {
                        items(names.chunked(2)) { pair ->
                            Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                                pair.forEach { key ->
                                    Pass(
                                        key,
                                        Modifier.weight(1f).hit {
                                            frontName = key
                                            s.open("accountInfo", key)
                                        },
                                        mini = true,
                                    )
                                }
                                if (pair.size < 2) Spacer(Modifier.weight(1f))
                            }
                        }
                    }
                else -> key(names) { CardStack(names, first) { frontName = names[it] } }
            }
        }
    }
}

@Composable
private fun CardStack(names: List<String>, front: Int, select: (Int) -> Unit) {
    val s = rz
    val b = bk
    val maxCards = min(4, names.size)
    val scope = rememberCoroutineScope()
    val haptic = LocalHapticFeedback.current
    var progress by remember(names) { mutableFloatStateOf(0f) }
    var playing by remember { mutableStateOf(false) }
    var operation by remember { mutableStateOf<Job?>(null) }
    val motion = b.raw.optInt("androidMotion")
    BoxWithConstraints(Modifier.fillMaxSize().navigationBarsPadding().padding(bottom = 82.dp)) {
        val count = minOf(maxCards, 1 + ((maxHeight.value - 146f) / 40f).toInt().coerceAtLeast(0))
        val pitch =
            if (count <= 1) 0.dp
            else ((maxHeight - maxWidth / 1.605f) / (count - 1)).coerceIn(40.dp, 57.dp)
        val cardW = minOf(maxWidth, (maxHeight - pitch * (count - 1)) * 1.605f).coerceAtLeast(90.dp)
        val distance = with(LocalDensity.current) { (cardW * .41f).toPx() }
        val state = rememberDraggableState { dy ->
            if (!playing) progress = (progress - dy / distance).coerceIn(-1f, 1f)
        }
        Box(
            Modifier.fillMaxSize()
                .draggable(
                    state,
                    Orientation.Vertical,
                    enabled = names.size > 1,
                    onDragStarted = { if (!playing) operation?.cancel() },
                    onDragStopped = { speed ->
                        if (!playing) {
                            val direction =
                                when {
                                    abs(progress) > .29f -> if (progress > 0) 1 else -1
                                    abs(speed) > 450f -> if (speed < 0) 1 else -1
                                    else -> 0
                                }
                            playing = true
                            operation =
                                scope.launch {
                                    if (motion != 2)
                                        animate(
                                            progress,
                                            direction.toFloat(),
                                            animationSpec =
                                                tween(
                                                    if (motion == 0) 230 else 130,
                                                    easing = FastOutSlowInEasing,
                                                ),
                                        ) { v, _ ->
                                            progress = v
                                        }
                                    if (direction != 0) {
                                        select((front + direction + names.size) % names.size)
                                        if (s.foreground) s.sounds.play(2, b)
                                        haptic.performHapticFeedback(
                                            HapticFeedbackType.TextHandleMove
                                        )
                                    }
                                    progress = 0f
                                    playing = false
                                }
                        }
                    },
                ),
            contentAlignment = Alignment.TopCenter,
        ) {
            val indexes =
                (0 until count).map { (front - it + names.size) % names.size }.toMutableList()
            if (progress > 0 && names.size > count) indexes.add((front + 1) % names.size)
            if (progress < 0 && names.size > count)
                indexes.add((front - count + names.size) % names.size)
            for ((rank, idx) in indexes.withIndex()) key(names[idx]) {
                val target =
                    when {
                        progress > 0 && idx == (front + 1) % names.size -> 0
                        progress > 0 -> rank + 1
                        progress < 0 && rank == 0 -> minOf(count, names.size - 1)
                        progress < 0 -> rank - 1
                        else -> rank
                    }
                val t = abs(progress)
                val moving = rank == 0 && progress < 0 || target == 0 && progress > 0
                val z =
                    if (moving)
                        if ((progress > 0 && t > .42f) || (progress < 0 && t < .58f)) 10f else 0f
                    else (6 - rank).toFloat()
                val start = if (target == 0 && progress > 0) count - 1 else minOf(rank, count - 1)
                val level = start + (target - start) * t
                val peek = if (playing && t > .6f) target != 0 else rank != 0
                val key = names[idx]
                Pass(
                    key,
                    Modifier.width(cardW)
                        .zIndex(z)
                        .graphicsLayer {
                            val jump = if (moving) sin(t * PI).toFloat() else 0f
                            translationY =
                                (count - 1 - level) * pitch.toPx() + jump * size.height * .36f
                            scaleX = 1f - .038f * level
                            scaleY = scaleX
                            rotationX = jump * -8f
                            rotationZ = jump * 3.7f
                            transformOrigin = TransformOrigin(.5f, 0f)
                            alpha =
                                if (rank == count && progress < 0) t
                                else if (target >= count) 1f - t else 1f
                            cameraDistance = 15f * density
                        }
                        .clip(round(22))
                        .combinedClickable(
                            onClick = {
                                if (!playing) {
                                    select(idx)
                                    s.open("accountInfo", key)
                                }
                            },
                            onLongClick = { s.open("accounts", key) },
                        ),
                    peek = peek,
                )
            }
        }
    }
}

@Composable
fun Pass(
    key: String,
    modifier: Modifier = Modifier,
    mini: Boolean = false,
    peek: Boolean = false,
    spec: JSONObject? = null,
    caption: String? = null,
    funds: Long? = null,
) {
    val s = rz
    val b = bk
    val card = spec ?: b.wallet.dict(key)
    val name = caption ?: b.accountName(key)
    val kind = card.optInt("type", b.accountType(key))
    val issuer = s.badge(key, card)
    val photo = card.str("cardArtwork")
    val art = card.str("cardDesign")
    val bank =
        s.library.dict("bankCards").optJSONArray(issuer)?.optJSONObject(if (kind == 2) 1 else 0)
    val bankArt = bank != null && kind in 1..2 && !card.flag("manual")
    val choice =
        when {
            isId(photo) -> photo
            s.library.objects("cardDesigns").any { it.str("id") == art } -> "rzcover-$art.jpg"
            bankArt -> bank!!.str("file")
            else -> "card-${card.optInt("paint",kind).coerceIn(0,7)}.png"
        }
    val balance = if (spec != null) funds else b.funds(key)
    val unit = card.str("displayCurrency", BASE)
    val credit = kind == 2 || kind == 4
    val value =
        if (balance == null) "未填写"
        else if (credit && balance > 0 && !b.hidden) "溢缴 " + money(balance, false, false)
        else money(balance, b.hidden, false)
    val ink = Color.White
    BoxWithConstraints(
        modifier
            .aspectRatio(1.605f)
            .shadow(if (mini) 4.dp else 9.dp, round(if (mini) 16 else 22))
            .clip(round(if (mini) 16 else 22))
            .background(rgb(0x254788))
    ) {
        ArtPicture(choice, Modifier.fillMaxSize(), isId(choice))
        Box(
            Modifier.fillMaxSize()
                .background(
                    Brush.verticalGradient(
                        listOf(Color.Black.copy(.3f), Color.Transparent, Color.Black.copy(.53f))
                    )
                )
        )
        val compact = maxWidth < 268.dp
        val cardHeight = maxHeight
        val narrow = maxWidth < 185.dp
        val pad = if (mini) 12.dp else if (compact) 14.dp else 19.dp
        Row(
            Modifier.fillMaxWidth().height(if (mini) 47.dp else 57.dp).padding(horizontal = pad),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            if (s.library.dict("logos").has(issuer)) Tile(issuer, if (mini || compact) 24 else 32)
            else
                Glyph(
                    when (kind) {
                        1 -> "Landmark"
                        3 -> "Banknote"
                        else -> "CreditCard"
                    },
                    if (mini) 20 else 26,
                    ink,
                )
            Space(9)
            T(
                name.ifBlank { "我的账户" },
                if (mini) 15 else if (compact) 17 else 19,
                ink,
                Bold,
                Modifier.weight(1f),
            )
            if (peek)
                AmountText("$unit $value", 15, ink, Semi, Modifier.weight(1.45f), TextAlign.End)
            else if (!mini) {
                if (!compact && name != s.typeName(kind))
                    T(s.typeName(kind), 13, ink.copy(.89f), Medium)
                Space(9)
                Canvas(Modifier.size(20.dp)) {
                    for (i in 0..3) drawArc(
                        ink,
                        -50f,
                        100f,
                        false,
                        Offset((-7 + i * 1.8f).dp.toPx(), (8 - i * 2).dp.toPx()),
                        Size((11 + 3 * i).dp.toPx(), (4 + 4 * i).dp.toPx()),
                        style = Stroke(1.5.dp.toPx(), cap = StrokeCap.Round),
                    )
                }
            }
        }
        if (!mini && !compact && kind in 1..2)
            ArtPicture(
                "chip.png",
                Modifier.offset(x = pad, y = maxHeight * .34f).size(39.dp, 29.dp),
            )
        if (!peek)
            Column(
                Modifier.align(Alignment.BottomStart)
                    .padding(horizontal = pad, vertical = if (mini || compact) 11.dp else 20.dp)
            ) {
                if (!mini && cardHeight > 112.dp)
                    AmountText(
                        if (credit) "总待还" else if (kind == 5) "存款余额" else "可支配余额",
                        14,
                        ink.copy(.9f),
                        Medium,
                        Modifier.heightIn(max = 21.dp),
                    )
                if (narrow)
                    AmountText(
                        "$unit $value",
                        17,
                        ink,
                        Heavy,
                        Modifier.heightIn(max = cardHeight * .30f),
                    )
                else
                    Row(
                        Modifier.fillMaxWidth().heightIn(max = cardHeight * .30f),
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        AmountText(
                            unit,
                            if (mini) 11 else 15,
                            ink.copy(.92f),
                            Semi,
                            Modifier.widthIn(max = if (mini) 26.dp else 38.dp),
                        )
                        Space(if (mini) 4 else 8)
                        AmountText(
                            value,
                            if (mini) 17 else if (compact) 23 else 30,
                            ink,
                            Heavy,
                            Modifier.weight(1f),
                        )
                        if (!mini && !compact)
                            AmountText(
                                "${b.rows.count{key.isNotEmpty()&&(it.from==key||it.to==key)}} 笔",
                                13,
                                ink,
                                Medium,
                                Modifier.widthIn(max = 62.dp).padding(start = 8.dp),
                            )
                    }
            }
    }
}
