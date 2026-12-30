package app.shizhang.pocketledger

import androidx.compose.foundation.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.semantics.*
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.unit.sp
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import kotlin.math.floor

internal const val PartSheetHeight = 436
internal const val PartKeysY = 154
internal const val PartGap = 6
internal data class PartFrame(val x: Float, val y: Int, val width: Float, val height: Int)

internal fun partKeyFrame(width: Float, available: Float, index: Int): PartFrame {
    val height = floor((available - PartKeysY - 3 * PartGap - 16) / 4).toInt().coerceIn(44, 52)
    val col = (width - 3 * PartGap) / 4
    return PartFrame(index % 4 * (col + PartGap), PartKeysY + index / 4 * (height + PartGap),
        col, if (index == 11) 2 * height + PartGap else height)
}

internal data class SavingsPart(
    val operation: SavingMove,
    val account: String,
    val parts: MutableMap<String, Long>,
    val reveal: Boolean,
)

internal fun Book.savingsLimit(op: SavingMove, key: String, parts: Map<String, Long>): Long {
    if (key !in accounts || isCredit(key) || accountType(key) == 5) return 0
    val other = parts.values.sum() - (parts[key] ?: 0)
    val cap = when {
        !op.take -> {
            val funds = spendable(key) ?: 0
            val target = goals.firstOrNull { it.str("id") == op.goal }?.long("target") ?: 0
            // Android's posting rules also enforce the remaining goal across the whole draft.
            if (target > 0) minOf(funds, target - goalSaved(op.goal) - other) else funds
        }
        op.goal.isNotEmpty() -> journal.sumOf {
            if (it.str("goal") == op.goal && it.str("account") == key) it.long("delta") else 0L
        }
        op.physical -> (spendable(op.deposit) ?: 0) - other
        else -> savedPair(key, op.deposit)
    }
    return maxOf(0L, cap)
}

internal data class PartDigits(val digits: String = "", val replace: Boolean = false) {
    val amount get() = if (digits.isEmpty()) 0L else parseCents(digits)
    fun press(key: String) = PartDigits(EntryAmount(digits, resolved = replace).press(key).digits)
    fun display(mask: Boolean) = if (mask) money(0, true) else "¥" + digits.ifEmpty { "0.00" }
}

internal fun partProblem(n: Long?, cap: Long, known: Boolean, take: Boolean, hidden: Boolean): String? = when {
    n == null || n !in 0..MAX_MONEY -> "请输入有效金额，最多保留两位小数。"
    n == 0L -> null
    !take && !known -> "请先在钱包填写账户余额。"
    n <= cap -> null
    hidden -> if (take) "超出可取回金额。" else "超出可存入金额。"
    else -> (if (take) "超出可取回金额，最多可取回 " else "超出可存入金额，最多可存入 ") + money(cap) + "。"
}

@Composable
internal fun SavingsAmountSheet(part: SavingsPart) {
    val s = rz
    val b = bk
    val page = LocalRoute.current
    val (op, account, parts) = part
    val existing = parts[account]
    var draft by remember { mutableStateOf(PartDigits(existing?.let(::decimal).orEmpty(), existing != null)) }
    var reveal by remember { mutableStateOf(part.reveal) }
    val mask = b.hidden && !reveal
    val cap by remember(b, part) { derivedStateOf { b.savingsLimit(op, account, parts) } }
    val n = draft.amount
    val clearing = n == 0L && existing != null
    val known = b.balance(account) != null
    val problem = partProblem(n, cap, known, op.take, mask)
    val ready = problem == null && (clearing || (n ?: 0) > 0)
    val action = if (op.take) "取回" else "存入"
    val hint = when {
        problem != null -> problem
        clearing -> "确认后将清空该账户的填写金额"
        !op.take && !known -> "请先在钱包填写账户余额。"
        mask -> "金额已隐藏，点右上角眼睛查看"
        else -> "最多可$action " + money(cap)
    }
    fun confirm() {
        if (!ready || page.closing || s.busy || s.navigation.top !== page) return
        val current = s.book
        val value = draft.amount ?: return
        if (partProblem(value, current.savingsLimit(op, account, parts), current.balance(account) != null, op.take, mask) != null) return
        if (value == 0L) parts.remove(account) else parts[account] = value
        s.pop()
    }
    Column(Modifier.fillMaxSize()) {
        Box {
            SheetHeader(action + "金额")
            if (b.hidden) IconTap(if (mask) "EyeOff" else "Eye",
                if (mask) "临时显示本页金额" else "隐藏本页金额",
                Modifier.align(Alignment.CenterEnd).padding(end = 10.dp, top = 6.dp), pal.tint, 18) { reveal = !reveal }
        }
        BoxWithConstraints(Modifier.fillMaxWidth().weight(1f).padding(horizontal = Design.inset)) {
            val w = maxWidth.value
            val available = maxHeight.value
            val last = partKeyFrame(w, available, 14)
            Box(Modifier.fillMaxWidth().verticalScroll(rememberScrollState())) {
                Spacer(Modifier.height((last.y + last.height + 16).dp))
                CardBox(Modifier.offset(y = 6.dp).height(136.dp)) {
                    Box(Modifier.fillMaxSize()) {
                        Box(Modifier.offset(14.dp, 14.dp)) { Tile(s.badge(account), 30) }
                        val fill = if (mask) "全部" else "全部（" + money(cap) + "）"
                        val textWidth = rememberTextMeasurer().measure(fill, TextStyle(fontSize = 14.sp, fontWeight = Medium)).size.width
                        val span = minOf(w * .49f, maxOf(72f, textWidth / LocalDensity.current.density + 22))
                        Box(Modifier.offset(53.dp, 7.dp).size((w - span - 69).coerceAtLeast(1f).dp, 44.dp),
                            contentAlignment = Alignment.CenterStart) { FitLabel(b.accountName(account), 16, pal.ink, Semi) }
                        val enabled = cap in 1..MAX_MONEY
                        Box(Modifier.offset((w - span - 10).dp, 7.dp).size(span.dp, 44.dp).alpha(if (enabled) 1f else .48f)
                            .hit(fill, enabled, style = PressStyle.Key) { draft = PartDigits(decimal(cap), true) }
                            .padding(vertical = 5.dp).background(pal.soft, CircleShape).padding(horizontal = 7.dp),
                            contentAlignment = Alignment.Center) { FitLabel(fill, 14, pal.tint, Semi) }
                        Box(Modifier.offset(y = 50.dp).fillMaxWidth().height(49.dp).padding(horizontal = 14.dp)
                            .clearAndSetSemantics { contentDescription = if (mask) "金额已隐藏" else draft.display(false) },
                            contentAlignment = Alignment.Center) {
                            AmountText(draft.display(mask), 36, if (draft.digits.isEmpty()) pal.muted else if (problem != null) pal.red else pal.ink, Heavy)
                        }
                        Box(Modifier.offset(y = 99.dp).fillMaxWidth().height(26.dp).padding(horizontal = 12.dp),
                            contentAlignment = Alignment.Center) {
                            FitLabel(hint, 13, if (problem != null || !op.take && !known && !clearing) pal.red else pal.muted)
                        }
                    }
                }
                for (i in 0..14) {
                    val f = partKeyFrame(w, available, i)
                    val label = when (i) { 7 -> "清空"; 11 -> "确认"; else -> entryKeys[i] }
                    val ok = i == 11
                    val tool = i % 4 == 3
                    val ink = if (!ok) pal.ink else if (ready) pal.onTint else pal.muted
                    Box(Modifier.offset(f.x.dp, f.y.dp).size(f.width.dp, f.height.dp)
                        .then(if (tool) Modifier else Modifier.surfaceShadow(Design.control, KeyShadow, pal))
                        .clip(round(Design.control))
                        .hit(label, enabled = !ok || ready, vibrate = !b.raw.flag("muteKeys"), pulse = Pulse.Key) {
                            if (ok) confirm() else draft = draft.press(label)
                        }
                        .background(if (ok && ready) pal.tint else if (tool) pal.functionKey else pal.paper),
                        contentAlignment = Alignment.Center) {
                        if (i == 3) Glyph("Delete", 21, ink, description = label)
                        else FitLabel(label, if (tool) 17 else 25, ink, if (ok) Semi else Medium, align = TextAlign.Center)
                    }
                }
            }
        }
    }
}
