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
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.text.style.*
import androidx.compose.ui.unit.*
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*
import org.json.JSONObject

fun RzState.typeName(type: Int) =
    library.optJSONArray("accountTypes")?.optJSONArray(type)?.optString(0) ?: "账户"

fun RzState.badge(key: String, spec: JSONObject = book.wallet.dict(key)): String {
    val value = spec.str("issuer").ifBlank { key }
    if (bankKind(spec.optInt("type", book.accountType(key)))) banks.match(value)?.let { return it }
    return standard(value)
}

data class CoverPick(
    val key: String,
    val title: String,
    val spec: JSONObject,
    val amount: Long?,
    val apply: (JSONObject) -> Unit,
)

@Composable
private fun WalletSummary(height: Int) {
    val b = bk
    val s = rz
    val day = LocalDate.now()
    val balances = remember(b) { b.knownBalances() }
    val missing = remember(b) { b.accounts.count { it !in b.excluded } - balances.size }
    val urgent = remember(b, day) {
        b.accounts.count { k -> b.isCredit(k) && b.cycles(k).any { it.remaining > 0 && it.due <= day.plusDays(3) } }
    }
    val alert = when {
        urgent > 0 && missing > 0 -> "临期$urgent · 待填$missing"
        urgent > 0 -> "临期 $urgent"
        missing > 0 -> "待填 $missing"
        else -> ""
    }
    val assets = remember(b) { balances.sumOf { max(0L, it) } }
    val debt = remember(b) { balances.sumOf { max(0L, -it) } }
    val known = balances.isNotEmpty()
    val net = if (known) money(assets - debt, b.hidden) else if (missing > 0) "待填写余额" else "暂无计入账户"
    val amounts = listOf(assets, debt).map { if (known) money(it, b.hidden) else "—" }
    val saved = remember(b) { b.journal.sumOf { it.long("delta") } }
    val goal = if (b.plans.any { "跳过" in it.str("reason") }) "存钱 · 计划有跳过" else "存钱 " + money(saved, b.hidden)
    val measure = rememberTextMeasurer()
    val density = LocalDensity.current
    fun widthOf(text: String, size: Int, weight: androidx.compose.ui.text.font.FontWeight) =
        measure.measure(text, TextStyle(fontSize = size.sp, fontWeight = weight, fontFeatureSettings = "tnum")).size.width / density.density
    CardBox(Modifier.height(height.dp), label = "净资产 $net，总资产 " + amounts[0] + "，总负债 " + amounts[1] + "，$alert，查看趋势",
        onClick = { s.open("worth") }) {
        BoxWithConstraints(Modifier.fillMaxSize()) {
            val w = maxWidth.value
            val pad = if (w < 320) 12f else 16f
            val reserve = if (urgent > 0 && missing > 0) 88f else if (alert.isNotEmpty()) 56f else 0f
            val textWidth = widthOf(goal, 14, Semi)
            val span = min(w - 2 * pad - 82 - reserve, max(78f, textWidth + 36)).coerceAtLeast(1f)
            val split = height - 44
            val netH = split - 43
            Row(Modifier.offset(pad.dp, 12.dp).height(22.dp), verticalAlignment = Alignment.CenterVertically) {
                T("净资产", 14, pal.muted, Medium, Modifier.width(48.dp))
                Glyph("ChartSpline", 14, pal.tint)
                if (reserve > 0) {
                    Space(12)
                    val ink = if (urgent > 0) pal.red else pal.tint
                    Box(Modifier.size(reserve.dp, 20.dp).background(ink.copy(.1f), round(7)).padding(horizontal = 4.dp),
                        contentAlignment = Alignment.Center) { FitLabel(alert, 12, ink, Semi) }
                }
            }
            Box(Modifier.offset(pad.dp, 39.dp).size((w - pad * 2).dp, netH.dp), contentAlignment = Alignment.CenterStart) {
                AmountText(net, if (known) min(36, (netH * .82f).roundToInt()) else 21, if (known) pal.ink else pal.muted, Heavy)
            }
            Box(Modifier.offset(pad.dp, split.dp).size((w - 2 * pad).dp, Design.stroke).background(pal.line))
            Box(Modifier.offset(maxWidth / 2, (split + 14).dp).size(Design.stroke, 16.dp).background(pal.line))
            val column = w / 2 - 2 * pad
            val wrap = amounts.any { widthOf(it, 15, Bold) > column - 46 }
            for (i in 0..1) {
                val x = (w * i / 2 + pad).dp
                Box(Modifier.offset(x, (split + if (wrap) 2 else 0).dp).size(44.dp, (if (wrap) 17 else 44).dp),
                    contentAlignment = Alignment.CenterStart) {
                    FitLabel(if (i == 0) "总资产" else "总负债", 13, pal.muted, Medium)
                }
                val gap = if (wrap) 0 else 46
                Box(Modifier.offset(x + gap.dp, (split + if (wrap) 19 else 0).dp).size((column - gap).dp, (if (wrap) 22 else 44).dp),
                    contentAlignment = Alignment.CenterStart) {
                    AmountText(amounts[i], 15, if (i == 1 && debt > 0 && !b.hidden) pal.expense else if (known) pal.ink else pal.muted)
                }
            }
            Box(Modifier.offset((w - pad - span).dp, 1.dp).size(span.dp, Design.action)
                .hit(goal, style = PressStyle.Key) { s.open("goals") }, contentAlignment = Alignment.Center) {
                Row(Modifier.fillMaxWidth().height(28.dp).background(pal.soft, CircleShape).padding(start = 11.dp, end = 8.dp),
                    verticalAlignment = Alignment.CenterVertically) {
                    val label = if (!b.hidden && textWidth * .72f > span - 34 && '¥' in goal) "存钱 " + compact(saved) else goal
                    FitLabel(label, 14, pal.tint, Semi, Modifier.weight(1f), TextAlign.Center)
                    Space(4)
                    Glyph("ChevronRight", 11, pal.tint)
                }
            }
        }
    }
}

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
    BoxWithConstraints(Modifier.fillMaxSize()) {
        val bottom = WindowInsets.navigationBars.asPaddingValues().calculateBottomPadding()
        val summary = walletSummary((maxHeight - bottom - 75.dp - Design.header).value)
        Column(Modifier.fillMaxSize()) {
            Row(Modifier.fillMaxWidth().height(Design.header).padding(horizontal = Design.inset),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(Design.actionStep - Design.action)) {
                T("钱包", Design.title, pal.ink, Heavy, Modifier.weight(1f))
                GlassAction(if (b.hidden) "显示金额" else "隐藏金额", { s.setHidden() }) {
                    Glyph(if (b.hidden) "EyeOff" else "Eye", 18)
                }
                if (names.size > 1) GlassAction(if (grid) "收拢卡片" else "展开全部账户", { grid = !grid }) {
                    Glyph(if (grid) "Layers" else "LayoutGrid", 18)
                }
                GlassAction("新建账户", { s.open("account") }) { Glyph("Plus", 18) }
            }
            Column(Modifier.padding(horizontal = Design.inset).fillMaxWidth().weight(1f)) {
                WalletSummary(summary)
                Row(
                    Modifier.fillMaxWidth().height(WalletHeading.dp),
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
                        Modifier.weight(1f).fillMaxHeight().hit("管理账户") { s.open("accounts") },
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        Space(2)
                        FitLabel("我的账户", 16, pal.ink, Semi, Modifier.width(67.dp))
                        Space(4)
                        FitLabel("· " + names.size + " 张", 14, pal.muted, Medium, Modifier.weight(1f))
                        T("管理", 14, pal.tint, Semi)
                        Space(4)
                        Glyph("ChevronRight", 11, pal.tint)
                    }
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
    face: () -> Float = { 1f },
    outerShadow: Boolean = false,
    heading: Float = 30f,
    logoSide: Float = 32f,
    miniWidth: Float = 0f,
    miniAlpha: () -> Float = { if (mini) 1f else 0f },
    displayedFunds: Long? = null,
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
    val asset = remember(issuer, s.library) {
        val logos = s.library.dict("logos")
        logos.str(issuer).ifEmpty { logos.str(standard(issuer)) }
    }
    val logo = artwork(asset.takeIf { it.isNotBlank() }?.let { "art/$it.png" }, 32)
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
    val balance = if (spec != null) funds else displayedFunds ?: b.funds(key)
    val unit = card.str("displayCurrency", BASE)
    val credit = kind == 2 || kind == 4
    val value =
        if (balance == null) (if (credit) "待填写" else "未填写")
        else if (credit && balance > 0 && !b.hidden) "溢缴 " + money(balance, false, false)
        else money(balance, b.hidden, false)
    val photoArt = isId(photo) || choice.startsWith("rzcover-")
    val light = bankArt && !photoArt && bank?.flag("light") == true
    val ink = if (light) rgb(0x19293a) else Color.White
    val day = LocalDate.now()
    val activity = remember(b, key, day, credit) {
        val due = if (credit) b.cycles(key, day).firstOrNull { it.remaining > 0 }?.due else null
        if (due == null) "${b.activityCounts[key] ?: 0} 笔" else {
            val left = due.toEpochDay() - day.toEpochDay()
            when {
                left < 0 -> "已过还款日 ${-left} 天"
                left == 0L -> "今天还款"
                left == 1L -> "明天还款"
                left <= 3 -> "$left 天后还款"
                else -> due.format(java.time.format.DateTimeFormatter.ofPattern("MM月dd日还款"))
            }
        }
    }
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
            .aspectRatio(PassRatio)
            .then(
                if (outerShadow) Modifier
                else Modifier.shadow(if (mini) 4.dp else 9.dp, round(if (mini) 16 else 22))
            )
            .clip(round(if (mini) 16 else 22))
            .background(if (light) rgb(0xdde5f0) else rgb(0x254788))
    ) {
        ArtPicture(choice, Modifier.fillMaxSize(), isId(choice))
        Box(Modifier.fillMaxSize().background(film).border(.6.dp, Color.White.copy(.22f), round(22)))
        val w = maxWidth
        val h = maxHeight
        val muted = ink.copy(.85f)
        @Composable fun brand(side: Int, at: Modifier) {
            Box(at.size(side.dp), contentAlignment = Alignment.Center) {
                if (logo != null) Image(logo.image, null, logo.fade(Modifier.fillMaxSize().clip(RoundedCornerShape(27))))
                else if (asset.isEmpty()) Glyph(when (kind) {
                    1 -> "Landmark"
                    3 -> "Banknote"
                    else -> "CreditCard"
                }, (side * .7f).roundToInt(), ink)
                else Box(Modifier.fillMaxSize().background(ink.copy(.12f), round(8)))
            }
        }
        val owner = name.ifBlank { "我的账户" }
        if (!mini) {
            Box(Modifier.fillMaxSize().graphicsLayer { alpha = 1 - miniAlpha() }) {
                if (kind in 1..2) ArtPicture("chip.png", Modifier.offset(w * .059f, h * .337f).size(w * .105f, w * .079f))
                Box(Modifier.offset(21.dp, h - 83.dp).height(20.dp), contentAlignment = Alignment.CenterStart) {
                    FitLabel(if (credit) "总待还" else if (kind == 5) "存款余额" else "可支配余额", 14, muted, Medium)
                }
                Box(Modifier.offset(21.dp, h - 49.dp).size(39.dp, 24.dp), contentAlignment = Alignment.CenterStart) {
                    AmountText(unit, 15, muted, Semi)
                }
                Box(Modifier.offset(64.dp, h - 63.dp).size((w - 161.dp).coerceAtLeast(1.dp), 46.dp), contentAlignment = Alignment.CenterStart) {
                    AmountText(value, if (balance == null) 22 else 30, ink, Heavy)
                }
                Box(Modifier.offset(w - 93.dp, h - 53.dp).size(73.dp, 30.dp), contentAlignment = Alignment.CenterEnd) {
                    FitLabel(activity, 13, ink, Medium)
                }
                Box(Modifier.fillMaxWidth().height(55.dp).graphicsLayer {
                    translationY = (heading - 30).dp.toPx() * (1 - face())
                }) {
                    brand(32, Modifier.offset(20.dp, 14.dp).graphicsLayer {
                        scaleX = mix(logoSide / 32, 1f, face())
                        scaleY = scaleX
                    })
                    Box(Modifier.offset(62.dp, 9.dp).size((w * .44f - 34.dp).coerceAtLeast(1.dp), 41.dp), contentAlignment = Alignment.CenterStart) {
                        FitLabel(owner, 19, ink, Heavy)
                    }
                }
                Box(Modifier.fillMaxWidth().height(55.dp).graphicsLayer { alpha = walletFull(face()) }) {
                    if (name != s.typeName(kind)) Box(Modifier.offset(w - 117.dp, 12.dp).size(63.dp, 36.dp), contentAlignment = Alignment.CenterEnd) {
                        FitLabel(s.typeName(kind), 13, muted, Medium)
                    }
                    Canvas(Modifier.offset(w - 41.dp, 20.dp).size(20.dp)) {
                        for (i in 0..3) drawArc(ink, -50f, 100f, false,
                            Offset((-7 + i * 1.8f).dp.toPx(), (8 - i * 2).dp.toPx()),
                            Size((11 + 3 * i).dp.toPx(), (4 + 4 * i).dp.toPx()),
                            style = Stroke(1.5.dp.toPx(), cap = StrokeCap.Round))
                    }
                }
                Box(Modifier.offset(w * .44f + 34.dp, 8.dp).size((w * .56f - 54.dp).coerceAtLeast(1.dp), 42.dp)
                    .clearAndSetSemantics {}.graphicsLayer {
                        translationY = (heading - 29).dp.toPx() * (1 - face())
                        alpha = walletPeek(face(), miniAlpha())
                    }, contentAlignment = Alignment.CenterEnd) {
                    AmountText("$unit $value", 15, ink, Semi)
                }
            }
        }
        if (mini || miniWidth > 0f) {
            val sw = if (miniWidth > 0f) miniWidth.dp else w
            val sh = sw / PassRatio
            val icon = if (sh >= 100.dp) 26 else 22
            val left = if (sw >= 175.dp) 14.dp else 11.dp
            Box(Modifier.align(Alignment.Center).size(sw, sh).graphicsLayer {
                alpha = miniAlpha()
                scaleX = w / sw
                scaleY = scaleX
            }) {
                brand(icon, Modifier.offset(left, left))
                Box(Modifier.offset(left + (icon + 7).dp, left).size((sw - left * 2 - (icon + 7).dp).coerceAtLeast(1.dp), icon.dp),
                    contentAlignment = Alignment.CenterStart) {
                    FitLabel(owner, if (sw >= 170.dp) 16 else 15, ink, Bold)
                }
                Box(Modifier.offset(left, sh - left - 23.dp).size(30.dp, 22.dp), contentAlignment = Alignment.CenterStart) {
                    AmountText(unit, 12, muted, Semi)
                }
                Box(Modifier.offset(left + 33.dp, sh - left - 30.dp).size((sw - left * 2 - 33.dp).coerceAtLeast(1.dp), 32.dp),
                    contentAlignment = Alignment.CenterStart) {
                    AmountText(value, if (balance == null) 15 else if (sw >= 170.dp) 20 else 17, if (balance == null) muted else ink, Heavy)
                }
            }
        }
    }
}
