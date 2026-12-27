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
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.input.*
import androidx.compose.ui.text.style.*
import androidx.compose.ui.unit.*
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*

@Composable
fun GoalsScreen() {
    val s = rz
    val b = bk
    fun create() {
        s.input =
            Input("新建存钱目标", hint = "给目标起个名字") { name ->
                if (name.length !in 1..32 || b.goals.any { it.str("name") == name })
                    s.say("请输入不重复的名称")
                else
                    s.input =
                        Input("目标金额（元）", hint = "留空表示不限金额", numeric = true) { value ->
                            val target = parseCents(value.ifEmpty { "0" })
                            if (target == null) s.say("金额格式不正确")
                            else {
                                val id = uuid()
                                val goal =
                                    json(
                                        "id" to id,
                                        "name" to name,
                                        "target" to target,
                                        "createdAt" to now(),
                                    )
                                s.change("已创建目标", after = { s.open("goal", id) }) {
                                    raw.patched("savingGoals" to (listOf(goal) + goals).array())
                                }
                            }
                        }
            }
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
        for (goal in b.goals) {
            val id = goal.str("id")
            val saved = b.goalSaved(id)
            val target = goal.long("target")
            CardBox(Modifier.hit { s.open("goal", id) }) {
                Row(Modifier.padding(17.dp), verticalAlignment = Alignment.CenterVertically) {
                    Glyph("Target", 27, pal.tint)
                    Space(12)
                    Column(Modifier.weight(1f)) {
                        T(goal.str("name"), 17, pal.ink, Semi)
                        Gap(4)
                        T(
                            money(saved, b.hidden) +
                                (if (target > 0) " / " + money(target, b.hidden) else ""),
                            15,
                            pal.muted,
                        )
                        if (target > 0 && !b.hidden) {
                            Gap(9)
                            Progress(saved, target)
                        }
                    }
                    Space()
                    Glyph("ChevronRight", 18, pal.muted)
                }
            }
            Gap()
        }
    }
}

@Composable
fun Progress(value: Long, cap: Long, ink: Color = pal.tint) {
    val fraction by
        animateFloatAsState(
            if (cap > 0) (value.toFloat() / cap).coerceIn(0f, 1f) else 0f,
            label = "进度",
        )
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
    val sources = b.accounts.filter { !b.isCredit(it) && b.accountType(it) != 5 }
    val available =
        b.journal
            .filter { it.str("goal") == id }
            .groupBy { it.str("account") }
            .mapValues { (_, events) -> events.sumOf { it.long("delta") } }
    val cycles = listOf("仅一次", "每天", "每周", "每月")
    val context = LocalContext.current
    fun move(take: Boolean) {
        val options = if (take) available.filterValues { it > 0 }.keys.toList() else sources
        if (options.isEmpty()) {
            if (take) s.say("还没有可以取回的金额")
            else
                s.question =
                    Question("请先添加来源账户", "可从现金、储蓄卡或电子钱包等账户存入。", "添加账户") { s.open("account") }
            return
        }
        s.choose(
            Choice(
                if (take) "选择取回账户" else "选择来源账户",
                options,
                show = {
                    b.accountName(it) +
                        "   " +
                        money((if (take) available[it] else b.funds(it)) ?: 0, b.hidden)
                },
                mark = { it },
            ) { key ->
                s.input =
                    Input(if (take) "取回金额（元）" else "存入金额（元）", numeric = true) { text ->
                        val n = parseCents(text)
                        if (n == null || n <= 0) s.say("请填写有效金额")
                        else
                            s.change(
                                if (take) "已取回" else "已存入",
                                undoable = true,
                                after = { if (!take) s.sounds.play(1, s.book) },
                            ) {
                                goalChange(id, key, if (take) -n else n)
                            }
                    }
            }
        )
    }
    fun addPlan() {
        if (sources.isEmpty()) {
            s.say("请先新建来源账户")
            return
        }
        s.chooseAccount("", false, title = "计划来源", preferred = sources) { key ->
            s.input =
                Input("每次存入（元）", numeric = true) { text ->
                    val n = parseCents(text)
                    if (n == null || n <= 0) s.say("请填写有效金额")
                    else
                        s.choose(
                            Choice("执行周期", cycles) { choice ->
                                chooseDay(context, LocalDate.now()) { day ->
                                    chooseTime(context, LocalTime.now()) { time ->
                                        val first = day.atTime(time)
                                        if (first < LocalDateTime.now().minusMinutes(1))
                                            s.say("请选择当前或未来的时间")
                                        else {
                                            val start = first.format(timestamp)
                                            val p =
                                                json(
                                                    "id" to uuid(),
                                                    "goal" to id,
                                                    "account" to key,
                                                    "amount" to n,
                                                    "cycle" to cycles.indexOf(choice),
                                                    "enabled" to true,
                                                    "first" to start,
                                                    "next" to start,
                                                )
                                            s.change("计划已保存", after = { s.tick() }) {
                                                raw.patched("savingPlans" to (plans + p).array())
                                            }
                                        }
                                    }
                                }
                            }
                        )
                }
        }
    }
    fun options() {
        s.choose(
            Choice("目标设置", listOf("重命名", "修改目标金额", "删除目标")) { choice ->
                if (choice == "删除目标") {
                    if (saved != 0L) s.say("请先取回已存金额")
                    else
                        s.question =
                            Question("删除目标？", "相关计划也会移除，原有账户余额不变。", "删除", true) {
                                s.change("目标已删除", back = true) {
                                    raw.patched(
                                        "savingGoals" to
                                            goals.filterNot { it.str("id") == id }.array(),
                                        "savingPlans" to
                                            plans.filterNot { it.str("goal") == id }.array(),
                                    )
                                }
                            }
                } else {
                    val name = choice == "重命名"
                    s.input =
                        Input(
                            choice,
                            if (name) spec.str("name") else decimal(target),
                            numeric = !name,
                        ) { raw ->
                            val n = parseCents(raw)
                            if (name && raw.isBlank() || !name && (n == null || n in 1 until saved))
                                s.say("请核对名称或金额")
                            else
                                s.patch(
                                    "savingGoals" to
                                        b.goals
                                            .map {
                                                if (it.str("id") != id) it
                                                else if (name) it.patched("name" to raw)
                                                else it.patched("target" to n)
                                            }
                                            .array()
                                )
                        }
                }
            }
        )
    }
    SheetPage(spec.str("name"), "设置", { options() }) {
        CardBox {
            Column(Modifier.padding(17.dp)) {
                T("已存入", 14, pal.muted)
                Gap(4)
                Amount(saved, 32, pal.ink)
                if (target > 0L) {
                    Gap()
                    if (!b.hidden) Progress(saved, target)
                    Gap()
                    T("目标 " + money(target, b.hidden), 14, pal.muted)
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
                        Option(b.accountName(key), money(value, b.hidden), "Wallet")
                    }
            }
        }
        Gap()
        Section("自动计划", "＋ 添加计划") { addPlan() }
        val plans = b.plans.filter { it.str("goal") == id }
        if (plans.isNotEmpty())
            CardBox {
                for (p in plans) {
                    val title =
                        cycles[p.optInt("cycle")] + " · " + money(p.long("amount"), b.hidden)
                    val status =
                        when {
                            !p.flag("enabled") -> "已暂停"
                            else -> p.str("next").take(16)
                        }
                    Option(title, status) {
                        s.choose(
                            Choice("计划操作", listOf(if (p.flag("enabled")) "暂停" else "继续", "删除计划")) {
                                action ->
                                val next =
                                    b.plans.mapNotNull {
                                        when {
                                            it.str("id") != p.str("id") -> it
                                            action == "删除计划" -> null
                                            else ->
                                                it.patched(
                                                    "enabled" to (action == "继续"),
                                                    "next" to it.str("next").ifBlank { now() },
                                                )
                                        }
                                    }
                                s.change("计划已更新", after = { s.tick() }) {
                                    raw.patched("savingPlans" to next.array())
                                }
                            }
                        )
                    }
                }
            }
        Hint("前台定时检查，下次打开时补做已到期的计划。余额不足会跳过，达到目标后自动暂停。")
        Section("存取记录")
        CardBox {
            val journal = b.journal.filter { it.str("goal") == id }
            if (journal.isEmpty()) Placeholder("暂无存取记录", icon = "PiggyBank")
            for (event in journal.take(80)) {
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
        }
    }
}
