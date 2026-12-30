package app.shizhang.pocketledger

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
import org.json.JSONObject

internal data class SavingForm(val goal: String = "", val plan: String? = null)

internal data class SavingMove(
    val goal: String = "",
    val deposit: String = "",
    val take: Boolean = false,
    val physical: Boolean = false,
)

internal fun nextPlanTime(start: LocalDateTime, cycle: Int, now: LocalDateTime): LocalDateTime? {
    if (start >= now) return start
    if (cycle == 0) return null
    val day = now.toLocalDate()
    val time = start.toLocalTime()
    val today =
        when (cycle) {
            2 ->
                day.plusDays(Math.floorMod(start.dayOfWeek.value - now.dayOfWeek.value, 7).toLong())
            3 -> YearMonth.from(day).dayClamped(start.dayOfMonth)
            else -> day
        }.atTime(time)
    if (today >= now) return today
    return when (cycle) {
        2 -> today.plusWeeks(1)
        3 -> YearMonth.from(day).plusMonths(1).dayClamped(start.dayOfMonth).atTime(time)
        else -> today.plusDays(1)
    }
}

internal fun Book.moveSavings(
    spec: SavingMove,
    parts: Map<String, Long>,
    date: String,
): JSONObject {
    require(parts.isNotEmpty() && parts.values.all { it in 1..MAX_MONEY }) { "请先填写金额" }
    require((spec.goal.isNotBlank()) xor (spec.deposit.isNotBlank())) { "请选择存入目标" }
    val deposit = spec.deposit
    val direction = if (spec.take) -1 else 1
    if (deposit.isNotBlank())
        require(deposit in accounts && accountType(deposit) == 5) { "存款账户已变更" }
    if (spec.goal.isNotEmpty()) require(date.take(10) <= today()) { "请选择今天或更早日期" }
    for ((source, amount) in parts) {
        require(amount <= savingsLimit(spec, source, parts)) { if (spec.take) "超出可取回金额" else "超出可存入金额" }
    }
    var next = this
    for ((source, n) in parts) {
        require(source in accounts && !isCredit(source) && accountType(source) != 5) { "请核对来源账户" }
        val from = if (spec.take) deposit else source
        val to = if (spec.take) source else deposit
        next =
            Book(
                if (spec.goal.isNotBlank()) next.goalChange(spec.goal, source, n * direction, date)
                else
                    next.post(
                        Bill(
                            type = "转账",
                            category = "",
                            from = from,
                            to = to,
                            date = date,
                            amount = n,
                            data = if (spec.physical) json() else json("savingsFlow" to direction),
                        )
                    )
            )
    }
    return next.raw
}

@Composable
internal fun SavingsPage(spec: SavingMove) {
    val b = bk
    val s = rz
    val title = if (spec.take) "取回" else "存入"
    val parts = rememberPage("parts") { mutableStateMapOf<String, Long>() }
    var stamp by rememberPage("stamp") { mutableStateOf(now()) }
    var physical by rememberPage("physical") {
        mutableStateOf(spec.physical || spec.take && spec.deposit.isNotEmpty() && (b.earmarked[spec.deposit] ?: 0L) <= 0L)
    }
    var reveal by rememberPage("reveal") { mutableStateOf(false) }
    val masked = b.hidden && !reveal
    val total = parts.values.sum()
    val operation = spec.copy(physical = physical)
    val sources = remember(b, operation) {
        b.accounts.filter { !b.isCredit(it) && b.accountType(it) != 5 }
            .associateWith { b.savingsLimit(operation, it, emptyMap()) }
            .filterValues { !spec.take || physical || it > 0 }
    }
    val balance = if (spec.goal.isNotEmpty()) b.goalSaved(spec.goal) else b.funds(spec.deposit) ?: 0L
    val palette = pal
    fun confirm() {
        val amounts = parts.toMap()
        val date = stamp
        if (amounts.isEmpty() || s.busy) return
        s.change(
            if (spec.take) "已取回" else "已存入",
            back = true,
            undoable = true,
            after = {
                val owner = s.stack.lastOrNull()
                val key = spec.goal.ifEmpty { spec.deposit }
                if (owner != null && owner.key == key && owner.name in listOf("goal", "accountInfo")) {
                    val final = if (spec.goal.isNotEmpty()) s.book.goalSaved(key) else s.book.funds(key) ?: 0L
                    owner.savingsChange().value = SavingsChange(balance, final, palette)
                }
                if (!spec.take) s.sounds.play(1, s.book)
            },
        ) {
            moveSavings(operation, amounts, date)
        }
    }
    SheetPage(title + if (spec.goal.isEmpty()) "存款" else if (spec.take) "" else "目标",
        "记账", if (total > 0) ({ confirm() }) else null) {
        CardBox {
            Column(Modifier.padding(horizontal = 14.dp)) {
                Row(Modifier.height(48.dp), verticalAlignment = Alignment.CenterVertically) {
                    if (spec.goal.isEmpty()) Tile(s.badge(spec.deposit), 30) else Glyph("Target", 22, pal.tint)
                    Space(10)
                    FitLabel(if (spec.goal.isEmpty()) b.accountName(spec.deposit)
                        else b.goals.firstOrNull { it.str("id") == spec.goal }?.str("name") ?: title,
                        17, pal.ink, Bold, Modifier.weight(1f))
                    if (b.hidden) IconTap(if (masked) "EyeOff" else "Eye",
                        if (masked) "临时显示本页金额" else "隐藏本页金额", ink = pal.tint) { reveal = !reveal }
                }
                Row(Modifier.height(58.dp)) {
                    Column(Modifier.weight(1f)) {
                        T("本次$title", 13, pal.muted)
                        Amount(total, 21, pal.tint, hidden = masked)
                    }
                    Column(Modifier.weight(1f), horizontalAlignment = Alignment.End) {
                        T("记账后存款", 13, pal.muted)
                        Amount(balance + if (spec.take) -total else total, 19, hidden = masked)
                    }
                }
            }
            Line()
            Option("日期", stamp.take(10), "Calendar") {
                s.chooseDay(LocalDate.parse(stamp.take(10))) {
                    stamp = pickedTimestamp(stamp, date = it)
                }
            }
            Option("时间", stamp.substring(11, 16), "Clock") {
                s.chooseTime(LocalTime.parse(stamp.substring(11, 16))) {
                    stamp = pickedTimestamp(stamp, time = it)
                }
            }
        }
        if (spec.deposit.isNotEmpty()) {
            Gap()
            Segments(
                if (spec.take) listOf("释放留存", "已实际转回") else listOf("留在原账户", "已实际转出"),
                if (physical) 1 else 0,
                Modifier.fillMaxWidth(),
            ) {
                if (physical != (it == 1)) {
                    if (spec.take) parts.clear()
                    physical = it == 1
                }
            }
        }
        val fill = spec.take && !physical && sources.isNotEmpty()
        Section(if (spec.take) "取回账户" else "从哪些账户存入", if (fill) "全部取回" else "") {
            if (fill) {
                parts.clear()
                parts.putAll(sources.filterValues { it in 1..MAX_MONEY })
            }
        }
        if (sources.isEmpty())
            Placeholder("没有可用来源", icon = "Wallet", action = "新建账户") { s.open("account") }
        else
            CardBox {
                for ((key, n) in sources) {
                    Row(
                        Modifier.fillMaxWidth()
                            .height(67.dp)
                            .hit("填写金额") {
                                s.open("savingAmount", item = SavingsPart(operation, key, parts, reveal))
                            }
                            .padding(14.dp),
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        Tile(s.badge(key), 35)
                        Space(10)
                        Column(Modifier.weight(1f)) {
                            T(b.accountName(key), 16, pal.ink, Semi)
                            AmountText(
                                if (spec.take && !physical) "已存 " + money(n, masked)
                                else "可支配 " + (b.spendable(key)?.let { money(it, masked) } ?: "未填写"),
                                13,
                                pal.muted,
                                Medium,
                            )
                        }
                        if (parts.containsKey(key))
                            Amount(
                                parts.getValue(key),
                                17,
                                pal.tint,
                                Modifier.weight(1f),
                                TextAlign.End, hidden = masked,
                            )
                        else T("填写金额", 14, pal.muted)
                        Glyph("ChevronRight", 13, pal.muted)
                    }
                    Line(56)
                }
            }
        Hint(if (physical) "仅记录已经发生的转账，双方实际余额都会更新。" else "资金留在原账户，存取只调整可支配金额，不计入收支。可同时填写多个来源。")
        Gap()
        CTA(if (parts.isEmpty()) "请选择账户并填写金额" else if (spec.goal.isNotEmpty())
            "确认$title · " + parts.size + " 个账户" else "记录 " + parts.size + " 笔转账", enabled = total > 0) { confirm() }
    }
}

@Composable
internal fun GoalEditor(form: SavingForm) {
    val b = bk
    val s = rz
    val plan = form.plan != null
    val id = form.plan ?: form.goal
    val old =
        rememberPage("initial") {
            (if (plan) b.plans else b.goals).find { it.str("id") == id } ?: json()
        }
    val field = if (plan) "amount" else "target"
    val protect = b.hidden && old.long(field) > 0
    var name by rememberPage("name") { mutableStateOf(old.str("name")) }
    var amount by
        rememberPage("amount") {
            mutableStateOf(
                if (protect) "" else old.long(field).takeIf { it > 0 }?.let(::decimal).orEmpty()
            )
        }
    var source by rememberPage("source") { mutableStateOf(old.str("account")) }
    var first by
        rememberPage("first") {
            mutableStateOf(
                old.str("first").ifBlank {
                    LocalDateTime.now().plusMinutes(5).withSecond(0).format(timestamp)
                }
            )
        }
    var deadline by rememberPage("deadline") { mutableStateOf(old.str("deadline")) }
    var cycle by rememberPage("cycle") { mutableIntStateOf(old.optInt("cycle")) }
    var enabled by rememberPage("enabled") { mutableStateOf(old.flag("enabled", true)) }
    val title =
        if (plan) if (id.isEmpty()) "自动存钱" else "编辑计划" else if (id.isEmpty()) "新建存钱目标" else "编辑目标"
    fun save() {
        val value = if (protect) old.long(field) else parseCents(amount.ifBlank { "0" })
        if (value == null || plan && value <= 0) {
            s.say("请核对金额")
            return
        }
        val uid = id.ifEmpty { uuid() }
        val item =
            if (plan) {
                if (source !in b.accounts || b.isCredit(source) || b.accountType(source) == 5) {
                    s.say("请选择来源账户")
                    return
                }
                val next =
                    nextPlanTime(
                        LocalDateTime.parse(first, timestamp),
                        cycle,
                        LocalDateTime.now().withSecond(0).withNano(0),
                    )
                if (enabled && next == null) {
                    s.say("一次性计划请选择未来时间")
                    return
                }
                old.patched(
                    "id" to uid,
                    "goal" to form.goal,
                    "cycle" to cycle,
                    "account" to source,
                    "amount" to value,
                    "enabled" to enabled,
                    "first" to first,
                    "next" to next?.format(timestamp).orEmpty(),
                    "reason" to "",
                )
            } else {
                if (
                    name.trim().length !in 1..32 ||
                        b.goals.any { it.str("name") == name.trim() && it.str("id") != uid }
                ) {
                    s.say("请核对名称或重名目标")
                    return
                }
                if (value != 0L && value < b.goalSaved(uid)) {
                    s.say("目标不能低于已存入金额")
                    return
                }
                old.patched(
                    "id" to uid,
                    "name" to name.trim(),
                    "target" to value,
                    "createdAt" to old.str("createdAt").ifBlank { now() },
                    "deadline" to deadline.takeIf { it.isNotEmpty() },
                )
            }
        s.change(
            "已保存",
            back = true,
            after = { if (plan) s.tick() else if (id.isBlank()) s.open("goal", uid) },
        ) {
            val list = if (plan) plans else goals
            require(id.isEmpty() || list.any { it.str("id") == id }) { "项目已变更" }
            val next =
                if (id.isBlank()) listOf(item) + list
                else list.map { if (it.str("id") == id) item else it }
            raw.patched((if (plan) "savingPlans" else "savingGoals") to next.array())
        }
    }
    SheetPage(title, "保存", { save() }) {
        CardBox {
            if (plan)
                Option("来源账户", b.accountName(source).ifBlank { "选择账户" }) {
                    s.chooseAccount(
                        source,
                        false,
                        preferred = b.accounts.filter { !b.isCredit(it) && b.accountType(it) != 5 },
                    ) {
                        source = it
                    }
                }
            else Field(name, "目标名称，例如旅行基金", Modifier.padding(12.dp)) { name = it }
            Line()
            if (protect) Option("金额", "已隐藏") { s.say("请先在钱包显示金额") }
            else
                Field(
                    amount,
                    if (plan) "每次存入（元）" else "目标金额（留空不限）",
                    Modifier.padding(12.dp),
                    number = true,
                ) {
                    amount = it
                }
            Line()
            Option(
                if (plan) "起始日期" else "目标日期",
                if (plan) first.take(10) else deadline.ifBlank { "不限日期" },
                "Calendar",
            ) {
                s.chooseDay(
                    runCatching { LocalDate.parse(if (plan) first.take(10) else deadline) }
                        .getOrDefault(LocalDate.now())
                ) {
                    if (plan) first = pickedTimestamp(first, date = it)
                    else deadline = it.toString()
                }
            }
            if (plan)
                Option("执行时间", first.substring(11, 16), "Clock") {
                    s.chooseTime(LocalTime.parse(first.substring(11, 16))) {
                        first = pickedTimestamp(first, time = it)
                    }
                }
            else if (deadline.isNotBlank()) Option("清除目标日期", tint = pal.tint) { deadline = "" }
        }
        Gap()
        if (plan) {
            Segments(listOf("一次", "每天", "每周", "每月"), cycle, Modifier.fillMaxWidth()) { cycle = it }
            Toggle("启用计划", enabled) { enabled = it }
            Hint("每月计划遇到较短的月份将按月底执行，下月恢复原来的日期。")
        }
        if (id.isNotEmpty())
            CTA(if (plan) "删除计划" else "删除目标", secondary = true, danger = true) {
                if (!plan && b.goalSaved(id) != 0L) {
                    s.say("请先取回已存金额")
                    return@CTA
                }
                s.ask("确认删除？", if (plan) "已存入的金额会保留" else "相关计划将一并删除", "删除", true) {
                    s.change("已删除", back = true, after = { if (!plan) s.pop() }) {
                        require(plan || goalSaved(id) == 0L) { "请先取回已存金额" }
                        raw.patched(
                            "savingPlans" to
                                plans
                                    .filterNot { it.str(if (plan) "id" else "goal") == id }
                                    .array(),
                            "savingGoals" to goals.filterNot { !plan && it.str("id") == id }.array(),
                        )
                    }
                }
            }
    }
}
