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
    var grid by rememberSaveable { mutableStateOf(false) }
    var frontName by rememberSaveable { mutableStateOf("") }
    val first = names.indexOf(frontName).coerceAtLeast(0)
    LaunchedEffect(s.newCard, names) {
        if (names.size < 2) grid = false
        if (s.newCard in names) frontName = s.newCard
    }
    val balances = b.knownBalances()
    val assets = balances.filter { it > 0 }.sum()
    val liabilities = -balances.filter { it < 0 }.sum()
    val credit = b.accounts.filter { b.isCredit(it) }
    val warning =
        remember(b, LocalDate.now()) {
            credit.count { k ->
                b.cycles(k).any { it.remaining > 0 && it.due <= LocalDate.now().plusDays(3) }
            }
        }
    val totalAvailable =
        b.accounts.filter { !b.isCredit(it) && it !in b.excluded }.mapNotNull { b.funds(it) }.sum()
    BoxWithConstraints(Modifier.fillMaxSize()) {
        val bottom = WindowInsets.navigationBars.asPaddingValues().calculateBottomPadding()
        val free = (maxHeight - bottom - 166.dp).value.coerceAtLeast(1f)
        val summary = (free * .285f).coerceIn(140f, 204f)
        val compactWindow = summary < 166
        val toolbar = (free * .105f).coerceIn(56f, 78f)
        val divider = (summary * .485f).roundToInt().dp
        Column(Modifier.fillMaxSize()) {
            Header("钱包", showDay = false)
            Column(Modifier.padding(horizontal = 19.dp).fillMaxWidth().weight(1f)) {
                CardBox(
                    Modifier.height(summary.dp)
                        .shadow(
                            7.dp,
                            round(22),
                            spotColor = pal.ink.copy(.13f),
                            ambientColor = Color.Transparent,
                        )
                        .hit("净资产走势") { s.open("worth") }
                ) {
                    Box(Modifier.fillMaxWidth().height(divider)) {
                        Row(
                            Modifier.padding(start = 17.dp, end = 10.dp),
                            verticalAlignment = Alignment.CenterVertically,
                        ) {
                            FitLabel("净资产", 14, pal.muted, Medium, Modifier.widthIn(max = 55.dp))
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
                                    else
                                        "存钱 " +
                                            money(b.journal.sumOf { it.long("delta") }, b.hidden),
                                    14,
                                    pal.tint,
                                    Semi,
                                    Modifier.weight(1f, false),
                                )
                                Glyph("ChevronRight", 17, pal.tint)
                            }
                        }
                        val moneySlot =
                            Modifier.align(Alignment.BottomStart)
                                .padding(horizontal = 17.dp)
                                .heightIn(max = divider - 33.dp)
                                .padding(bottom = 3.dp)
                        if (balances.isEmpty())
                            FitLabel(
                                if (names.isEmpty()) "暂无计入账户" else "待填写余额",
                                21,
                                pal.muted,
                                Bold,
                                moneySlot,
                            )
                        else
                            Amount(
                                assets - liabilities,
                                if (compactWindow) 29 else 36,
                                pal.ink,
                                moneySlot,
                                weight = Heavy,
                            )
                    }
                    Line()
                    Row(
                        Modifier.fillMaxWidth().weight(1f).padding(horizontal = 17.dp),
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        for (i in 0..1) {
                            if (i == 1) {
                                Box(
                                    Modifier.width(Design.stroke)
                                        .height((summary * .515f - 28).dp)
                                        .background(pal.line)
                                )
                                Space(14)
                            }
                            Column(Modifier.weight(1f).padding(end = if (i == 0) 6.dp else 0.dp)) {
                                FitLabel(
                                    if (i == 0) "总资产" else "总负债",
                                    13,
                                    pal.muted,
                                    Medium,
                                    Modifier.heightIn(max = 19.dp),
                                )
                                Box(
                                    Modifier.height(if (compactWindow) 25.dp else 31.dp),
                                    contentAlignment = Alignment.CenterStart,
                                ) {
                                    if (balances.isEmpty()) FitLabel("—", 20, pal.muted, Bold)
                                    else
                                        Amount(
                                            if (i == 0) assets else liabilities,
                                            if (compactWindow) 17 else 21,
                                            if (i == 1 && liabilities != 0L && !b.hidden)
                                                pal.expense
                                            else pal.ink,
                                        )
                                }
                                val detail =
                                    if (i == 0) {
                                        if (balances.isEmpty()) "计入 0 个账户"
                                        else "可支配 " + money(totalAvailable, b.hidden)
                                    } else if (warning > 0) "$warning 个账户临期或逾期"
                                    else "${credit.size} 个信用账户"
                                AmountText(
                                    detail,
                                    12,
                                    if (i == 1 && warning > 0) pal.tint else pal.muted,
                                    Medium,
                                    Modifier.heightIn(max = 17.dp),
                                )
                            }
                        }
                    }
                }
                Row(
                    Modifier.fillMaxWidth().height(toolbar.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    val undo = s.banner?.takeIf {
                        it.removedCard != null && s.drop == WalletDrop.Idle && s.removal == null
                    }
                    if (undo != null) {
                        Row(Modifier.weight(1f).height(48.dp), verticalAlignment = Alignment.CenterVertically) {
                            FitLabel(undo.text, 15, pal.muted, Medium, Modifier.weight(1f))
                            Box(Modifier.width(92.dp).height(48.dp).hit("撤销移出") {
                                if (!s.busy && s.banner === undo) {
                                    s.banner = null
                                    undo.undo?.invoke()
                                }
                            }, contentAlignment = Alignment.Center) { T("撤销移出", 15, pal.tint, Semi) }
                        }
                    } else Row(
                        Modifier.weight(1f).height(48.dp).hit("管理账户") { s.open("accounts") },
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        FitLabel("我的账户", 19, pal.ink, Bold, Modifier.widthIn(max = 95.dp))
                        Glyph("ChevronRight", 16, pal.muted)
                        Space(6)
                        if (names.size > 1)
                            Crossfade(grid, animationSpec = tween(motion.ms(Motion.fade)), label = "账户数量") { expanded ->
                                T(if (expanded) "${names.size} 个" else "${first+1} / ${names.size}", 13, pal.muted)
                            }
                    }
                    if (names.size > 1)
                        Crossfade(grid, animationSpec = tween(motion.ms(Motion.fade)), label = "账户布局") { expanded ->
                            IconTap(
                                if (expanded) "Layers" else "LayoutGrid",
                                if (expanded) "收拢卡片" else "展开全部账户",
                                size = 21,
                            ) { grid = !grid }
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
                    else -> CardDeck(names, first, grid) { frontName = it }
                }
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
    outerShadow: Boolean = false,
    peekHeight: Float = 48f,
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
    // Card logos are already padded in the shared iOS catalogue. Draw the
    // original edge to edge and clip the image itself, including on tilted cards.
    val logo = remember(issuer, s.library) {
        val logos = s.library.dict("logos")
        val asset = logos.str(issuer).ifEmpty { logos.str(standard(issuer)) }
        if (asset.isBlank()) null else s.art.load("art/$asset.png")?.asImageBitmap()
    }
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
    val photoArt = isId(photo) || choice.startsWith("rzcover-")
    val light = bankArt && !photoArt && bank?.flag("light") == true
    val ink = if (light) rgb(0x19293a) else Color.White
    val count = remember(b, key) { b.activityCounts[key] ?: 0 }
    val film =
        if (photoArt)
            Brush.verticalGradient(
                0f to Color.Black.copy(.72f),
                .19f to Color.Black.copy(.56f),
                .41f to Color.Black.copy(.06f),
                .52f to Color.Black.copy(.065f),
                .78f to Color.Black.copy(.61f),
                1f to Color.Black.copy(.76f),
            )
        else {
            val end = if (light) Color.White.copy(.32f) else Color.Black.copy(.25f)
            Brush.verticalGradient(listOf(end, Color.Transparent, end))
        }
    BoxWithConstraints(
        modifier
            .aspectRatio(1.605f)
            .then(
                if (outerShadow) Modifier
                else Modifier.shadow(if (mini) 4.dp else 9.dp, round(if (mini) 16 else 22))
            )
            .clip(round(if (mini) 16 else 22))
            .background(rgb(0x254788))
    ) {
        val ms = motion.ms(Motion.fade)
        Crossfade(choice, animationSpec = tween(ms), label = "卡面") { image ->
            ArtPicture(image, Modifier.fillMaxSize(), isId(image))
        }
        Box(
            Modifier.fillMaxSize()
                .background(film)
                .border(.6.dp, Color.White.copy(.22f), round(if (mini) 16 else 22))
        )
        val compact = maxWidth < 268.dp
        val cardHeight = maxHeight
        val narrow = maxWidth < 185.dp
        val pad = if (mini) 12.dp else if (compact) 14.dp else 20.dp
        Crossfade(peek, animationSpec = tween(ms), label = "卡片摘要") { summary ->
            Row(
                Modifier.fillMaxWidth()
                    .height(if (mini) 47.dp else if (summary) peekHeight.dp else 55.dp)
                    .padding(horizontal = pad),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                if (logo != null) {
                    val side =
                        if (summary) min(32, (peekHeight * .67f).toInt())
                        else if (mini || compact) 24 else 32
                    Image(logo, null, Modifier.size(side.dp).clip(RoundedCornerShape(27)))
                } else
                    Glyph(
                        when (kind) {
                            1 -> "Landmark"
                            3 -> "Banknote"
                            else -> "CreditCard"
                        },
                        if (summary) min(26, (peekHeight * .62f).toInt()) else if (mini) 20 else 26,
                        ink,
                    )
                Space(9)
                val accountTitle = name.ifBlank { "我的账户" }
                val size = if (mini) 15 else if (compact) 17 else 19
                if (accountTitle.length <= 10)
                    FitLabel(accountTitle, size, ink, Bold, Modifier.weight(1f))
                else T(accountTitle, size, ink, Bold, Modifier.weight(1f))
                Space(5)
                if (summary)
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
        }
        if (!mini && !compact && kind in 1..2)
            ArtPicture(
                "chip.png",
                Modifier.offset(x = pad, y = maxHeight * .34f)
                    .size(maxWidth * .105f, maxWidth * .079f),
            )
        // Retain the real footer on every card. A lifted front card can expose
        // its neighbour well before the stack has moved to the next slot.
        Column(
            Modifier.align(Alignment.BottomStart)
                .then(if (peek) Modifier.clearAndSetSemantics {} else Modifier)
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
                            "$count 笔",
                            13,
                            ink,
                            Medium,
                            Modifier.widthIn(max = 62.dp).padding(start = 8.dp),
                        )
                }
        }
    }
}
