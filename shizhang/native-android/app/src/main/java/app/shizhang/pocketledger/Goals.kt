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
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.*
import androidx.compose.ui.platform.*
import androidx.compose.ui.layout.*
import kotlinx.coroutines.flow.first
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.input.*
import androidx.compose.ui.text.style.*
import androidx.compose.ui.unit.*
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*

internal fun savingsAmountAt(initial: Long, final: Long, elapsedMs: Double): Long {
    if (elapsedMs <= 0) return initial
    if (elapsedMs >= 480) return final
    val left = 1 - elapsedMs / 480
    val delta = (final.toDouble() - initial) * (1 - left * left * left)
    return initial + if (delta < 0) -(-delta).roundToLong() else delta.roundToLong()
}

internal fun savingsProgress(value: Long, cap: Long) =
    if (cap > 0) fraction(value.toFloat() / cap) else 0f

internal fun savingsCaption(value: Long, target: Long, hidden: Boolean) = when {
    hidden || target <= 0 -> "已存金额"
    value >= target -> "已达成"
    else -> "%.1f%% · 还差 ".format(java.util.Locale.ROOT, value * 100.0 / target) + money(target - value)
}

internal class SavingsChange(val initial: Long, val final: Long, private val palette: Palette) {
    fun canAnimate(value: Long, colors: Palette, visible: Boolean, enabled: Boolean) =
        visible && enabled && initial != final && final == value && palette.dark == colors.dark &&
            palette.tint == colors.tint && palette.income == colors.income
}
internal fun Route.savingsChange() = retain("savedAmount") { mutableStateOf<SavingsChange?>(null) }

// Only a committed movement owns a clock. Losing visibility or changing the
// palette paints the ledger value immediately, even while frame delivery is paused.
@Composable
internal fun SavingsReadout(value: Long, content: @Composable (Long) -> Unit) {
    val s = rz
    val b = bk
    val page = LocalRoute.current
    var change by page.savingsChange()
    val event = change
    var visible by remember { mutableStateOf(false) }
    val active = event?.canAnimate(
        value, pal,
        visible && s.foreground && LocalWindowInfo.current.isWindowFocused &&
            s.stack.lastOrNull() === page && !page.closing,
        !b.hidden && motion.full && !b.raw.flag("muteSaveFeedback"),
    ) == true
    var frame by remember(event) { mutableLongStateOf(event?.initial ?: value) }
    LaunchedEffect(event, active, value) {
        if (event == null) return@LaunchedEffect
        try {
            if (active) {
                snapshotFlow { s.navigation.top === page }.first { it }
                frames(480) { frame = savingsAmountAt(event.initial, value, it * 480.0) }
            }
        } finally {
            frame = value
            if (change === event) change = null
        }
    }
    DisposableEffect(page) { onDispose { change = null } }
    Box(Modifier.fillMaxWidth().onGloballyPositioned { visible = !it.boundsInWindow().isEmpty }) {
        content(if (active) frame else value)
    }
}

@Composable
fun GoalsScreen() {
    val s = rz
    val b = bk
    fun create() {
        s.open("goalForm", item = SavingForm())
    }
    SheetPage("存钱目标", "新建", { create() }) {
        CardBox {
            Column(Modifier.padding(18.dp)) {
                T("已留存金额", 14, pal.muted, Medium)
                Gap(5)
                Amount(b.journal.sumOf { it.long("delta") }, 31)
                Gap(6)
                T(
                    "${b.goals.size} 个目标  ·  ${b.plans.count{it.flag("enabled")}} 个进行中的计划",
                    13,
                    pal.muted,
                )
            }
        }
        Hint("资金仍在原账户，只减少可支配余额。存入和取回均不计入收支。")
        if (b.goals.isEmpty())
            Placeholder("还没有存钱目标", "先设置目标，再选择从哪里存入", "PiggyBank", "新建目标") { create() }
        val totals = remember(b) { b.journal.groupBy { it.str("goal") }.mapValues { (_, events) -> events.sumOf { it.long("delta") } } }
        for (goal in b.goals) key(goal.str("id")) {
            val id = goal.str("id")
            val saved = totals[id] ?: 0L
            val target = goal.long("target")
            val reached = target > 0 && saved >= target
            CardBox(onClick = { s.open("goal", id) }) {
                Column(Modifier.padding(16.dp)) {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Glyph(if (reached) "CircleCheck" else "Target", 26, pal.tint)
                        Space(10)
                        T(goal.str("name"), 18, pal.ink, Bold, Modifier.weight(1f))
                        Glyph("ChevronRight", 16, pal.muted)
                    }
                    Gap()
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Amount(saved, 25, modifier = Modifier.weight(1.2f))
                        AmountText(
                            if (target == 0L) "自由存钱" else "目标 " + money(target, b.hidden),
                            14,
                            pal.muted,
                            Medium,
                            Modifier.weight(1f),
                            TextAlign.End,
                        )
                    }
                    Gap()
                    if (!b.hidden && target > 0) Progress(saved, target)
                    Gap(6)
                    Row {
                        T(
                            savingsCaption(saved, target, b.hidden),
                            13,
                            if (reached && !b.hidden) pal.income else pal.muted,
                            modifier = Modifier.weight(1f),
                        )
                        T(
                            goal.str("deadline").let { if (it.isBlank()) "不限日期" else "$it 前" },
                            13,
                            pal.muted,
                        )
                    }
                }
            }
            Gap()
        }
    }
}

@Composable
fun Progress(value: Long, cap: Long, ink: Color = pal.tint) {
    val fraction = savingsProgress(value, cap)
    Box(Modifier.fillMaxWidth().height(7.dp).clip(CircleShape).background(pal.line)) {
        Box(Modifier.fillMaxWidth(fraction).fillMaxHeight().background(ink, CircleShape))
    }
}

@Composable
fun GoalDetail(id: String) {
    val s = rz
    val b = bk
    val spec = b.goals.firstOrNull { it.str("id") == id } ?: return
    val saved = b.goalSaved(id)
    val target = spec.long("target")
    val available =
        b.journal
            .filter { it.str("goal") == id }
            .groupBy { it.str("account") }
            .mapValues { (_, events) -> events.sumOf { it.long("delta") } }
    val cycles = listOf("仅一次", "每天", "每周", "每月")
    fun move(take: Boolean) {
        s.open("savingMove", item = SavingMove(goal = id, take = take))
    }
    fun addPlan() {
        s.open("goalForm", item = SavingForm(id, ""))
    }
    fun options() {
        s.open("goalForm", item = SavingForm(id))
    }
    SheetPage(spec.str("name"), "设置", { options() }) {
        CardBox {
            SavingsReadout(saved) { current ->
                Column(Modifier.padding(17.dp)) {
                    T("已存入", 14, pal.muted)
                    Gap(4)
                    Amount(current, 32, pal.ink)
                    if (spec.str("deadline").isNotEmpty()) T(spec.str("deadline") + " 前", 13, pal.muted)
                    if (target > 0L) {
                        Gap()
                        if (!b.hidden) Progress(current, target)
                        Gap()
                        T(savingsCaption(current, target, b.hidden), 13,
                            if (!b.hidden && current >= target) pal.income else pal.muted)
                        AmountText("目标 " + money(target, b.hidden), 14, pal.muted, Medium)
                    }
                }
            }
        }
        Gap()
        Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
            CTA("存入", Modifier.weight(1f)) { move(false) }
            CTA("取回", Modifier.weight(1f), secondary = true) { move(true) }
        }
        if (available.any { it.value > 0 }) {
            Gap()
            Section("留存来源")
            CardBox {
                available
                    .filterValues { it > 0L }
                    .forEach { (key, value) ->
                        MoneyOption(b.accountName(key), money(value, b.hidden), "Wallet")
                    }
            }
        }
        Gap()
        Section("自动计划", "＋ 添加计划") { addPlan() }
        val plans = b.plans.filter { it.str("goal") == id }
        if (plans.isNotEmpty())
            CardBox {
                for (p in plans) {
                    val title = cycles[p.optInt("cycle")]
                    val status =
                        when {
                            !p.flag("enabled") -> "已暂停"
                            else -> p.str("next").take(16)
                        }
                    MoneyOption(
                        b.accountName(p.str("account")) + " · " + title,
                        money(p.long("amount"), b.hidden),
                    ) {
                        s.open("goalForm", item = SavingForm(id, p.str("id")))
                    }
                    T(
                        status + "  " + p.str("reason"),
                        13,
                        pal.muted,
                        modifier = Modifier.padding(start = 16.dp, bottom = 10.dp),
                    )
                }
            }
        Hint("前台定时检查，下次打开时补做已到期的计划。余额不足会跳过，达到目标后自动暂停。")
        Section("存取记录")
        CardBox {
            val journal = b.journal.filter { it.str("goal") == id }
            if (journal.isEmpty()) Placeholder("暂无存取记录", icon = "PiggyBank")
            var limit by rememberPage("records") { mutableIntStateOf(30) }
            for (event in journal.take(limit)) {
                val n = event.long("delta")
                Row(Modifier.padding(15.dp), verticalAlignment = Alignment.CenterVertically) {
                    Column(Modifier.weight(1f)) {
                        T(b.accountName(event.str("account")), 16, pal.ink, Semi)
                        T(event.str("date").take(16), 12, pal.muted)
                    }
                    if (n == 0L) T("本次已跳过", 13, pal.muted)
                    else
                        Amount(
                            n,
                            16,
                            if (n > 0) pal.income else pal.expense,
                            prefix = if (n > 0) "+" else "",
                        )
                }
            }
            if (journal.size > limit) Option("更多记录", tint = pal.tint) { limit += 50 }
        }
    }
}
