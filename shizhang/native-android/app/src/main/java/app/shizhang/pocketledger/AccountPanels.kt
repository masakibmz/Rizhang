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
import androidx.compose.ui.unit.*
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*

@Composable
internal fun CardSettings(key: String) {
    val s = rz
    val b = bk
    val index = b.accounts.indexOf(key)
    if (index < 0) return
    fun move(to: Int) {
        if (to == index || to !in b.accounts.indices) return
        val order = b.accounts.toMutableList()
        order.add(to, order.removeAt(index))
        s.patch("cardOrder" to (order + b.removed).array(), message = "排序已保存")
    }
    SheetPage("卡片设置", "编辑", { s.open("account", key) }) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Tile(s.badge(key), 36)
            Space()
            T(b.accountName(key), 19, pal.ink, Bold)
        }
        Gap()
        CardBox {
            Toggle("在钱包显示卡片", key !in b.hiddenCards, "隐藏后仍可记账和接收提醒") {
                s.patch(
                    "hiddenCards" to (if (it) b.hiddenCards - key else b.hiddenCards + key).array()
                )
            }
            Line()
            Toggle("计入净资产", key !in b.excluded, "同时影响总资产、总负债和历史曲线") {
                s.patch("worthExcluded" to (if (it) b.excluded - key else b.excluded + key).array())
            }
            Line()
            Toggle("默认记账账户", b.defaultAccount == key, "关闭后按分类推荐最近使用的账户") {
                s.patch("account" to if (it) key else "")
            }
        }
        Gap()
        CardBox {
            Option("卡片顺序", "第 ${index+1} / ${b.accounts.size} 位")
            Row(Modifier.padding(12.dp), horizontalArrangement = Arrangement.spacedBy(7.dp)) {
                listOf("置顶", "上移", "下移").forEachIndexed { i, label ->
                    val to = listOf(0, index - 1, index + 1)[i]
                    CTA(
                        label,
                        Modifier.weight(1f),
                        secondary = true,
                        enabled = to != index && to in b.accounts.indices,
                    ) {
                        move(to)
                    }
                }
            }
        }
        Hint("长按钱包中的卡片也可拖动排序。这里的顺序包含已隐藏的卡片。")
        CTA("移出钱包", danger = true, secondary = true) { s.removeAccount(key) }
    }
}

@Composable
internal fun ReconcilePage(key: String) {
    val s = rz
    val b = bk
    val credit = b.isCredit(key)
    val current = b.balance(key)
    var mode by rememberPage("mode") { mutableIntStateOf(0) }
    var sign by
        rememberPage("sign") { mutableIntStateOf(if (credit && (current ?: 0L) > 0) 1 else 0) }
    var reveal by remember { mutableStateOf(false) }
    var input by remember { mutableStateOf("") }
    SheetPage("账户对账") {
        Segments(listOf("余额校准", "校准历史"), mode, Modifier.fillMaxWidth()) { mode = it }
        Gap()
        if (b.hidden && !reveal) {
            Placeholder("金额已隐藏", "仅在本次对账中显示余额", "EyeOff", "临时显示并核对") { reveal = true }
            return@SheetPage
        }
        if (b.hidden)
            CTA("重新隐藏", secondary = true) {
                reveal = false
                input = ""
            }
        if (mode == 1) {
            val history = b.raw.objects("adjustments").filter { it.str("account") == key }
            if (history.isEmpty())
                Placeholder("还没有校准记录", "核对余额后可在这里查看变动", "Clock", "去对账") { mode = 0 }
            history.forEach { r ->
                CardBox {
                    MoneyOption(r.str("date").take(16), money(r.long("delta")))
                    MoneyOption("校准前", if (r.flag("known")) money(r.long("before")) else "未填写")
                    MoneyOption("校准后", money(r.long("after")))
                }
                Gap()
            }
        } else {
            Section(b.accountName(key))
            CardBox { MoneyOption("账面余额", current?.let { money(it) } ?: "未填写") }
            Gap()
            if (credit) Segments(listOf("待还", "溢缴"), sign, Modifier.fillMaxWidth()) { sign = it }
            Gap()
            Field(
                input,
                if (!credit) "实际余额" else if (sign == 0) "实际待还" else "实际溢缴",
                number = true,
            ) {
                input = it
            }
            val actual = parseCents(input)?.let { if (credit && sign == 0) -it else it }
            val delta = actual?.minus(current ?: 0L)
            Gap()
            CardBox { MoneyOption("校准差额", delta?.let { money(it) } ?: "—") }
            Hint("只调整余额，不计收支，不影响账期与留存。")
            CTA("核对并确认", enabled = actual != null && current != actual) {
                if (actual != null)
                    s.ask("确认校准？", "实际余额 ${money(actual)}\n差额 ${money(delta!!)}", "确认校准") {
                        s.change("已校准", back = true) {
                            require(balance(key) == current) { "余额已变化，请重新核对" }
                            calibrate(key, actual)
                        }
                    }
            }
        }
    }
}

internal fun RzState.repay(key: String, cycle: Cycle?, amount: Long? = null) {
    val payer = book.accounts.firstOrNull { it != key && !book.isCredit(it) }.orEmpty()
    val n = amount ?: if (book.hidden) 0 else cycle?.remaining ?: 0L
    entry(
        Draft(
            Bill(
                type = "还款",
                category = "",
                from = payer,
                to = key,
                amount = n,
                data = json("statementID" to cycle?.id),
            )
        )
    )
}

@Composable
internal fun CreditPage(key: String, identifier: String? = null) {
    val b = bk
    val s = rz
    val all = remember(b, key, LocalDate.now()) { b.cycles(key) }
    var history by rememberPage("history") { mutableStateOf(false) }
    val current =
        all.firstOrNull { it.remaining > 0 && it.end <= LocalDate.now() } ?: all.lastOrNull()
    val selected = if (identifier != null) all.find { it.id == identifier } else current
    SheetPage(if (identifier == null) "账期与还款" else "历史账期", "设置", { s.open("account", key) }) {
        if (identifier == null)
            Segments(listOf("当前账期", "历史账期"), if (history) 1 else 0, Modifier.fillMaxWidth()) {
                history = it == 1
            }
        Gap()
        if (history) {
            val closed = all.filter { it.end <= LocalDate.now() }.asReversed()
            if (closed.isEmpty()) Placeholder("还没有已出账的账期", icon = "Calendar")
            CardBox {
                closed.forEach { cycle ->
                    MoneyOption(
                        "${cycle.end} 结账",
                        if (cycle.remaining == 0L) "已结清" else money(cycle.remaining, b.hidden),
                    ) {
                        s.open("credit", key, cycle.id)
                    }
                }
            }
        } else if (selected != null) {
            CardBox {
                Option(
                    if (selected.end > LocalDate.now()) "未出账" else "还款日",
                    selected.due.toString(),
                    "Calendar",
                )
                Line()
                MoneyOption("账期金额", money(selected.amount, b.hidden))
                MoneyOption("已抵扣", money(selected.paid, b.hidden))
                MoneyOption("剩余应还", money(selected.remaining, b.hidden))
            }
            Gap()
            if (selected.remaining > 0 && identifier == null) CTA("记还款") { s.repay(key, selected) }
            Section("账期流水", "共 ${selected.purchases.size} 笔")
            CardBox {
                if (selected.purchases.isEmpty()) Option("暂无关联消费")
                else
                    Option("查看本期流水", icon = "List") {
                        s.open("list", item = ListFilter("账期流水", selected.purchases.toSet()))
                    }
            }
            Section("关联还款")
            CardBox {
                if (selected.applied.isEmpty()) Option("尚无关联还款")
                selected.applied.forEach { (id, n) ->
                    val r = b.byId[id] ?: return@forEach
                    MoneyOption("${r.day} · 本期抵扣", money(n, b.hidden)) { s.open("detail", id) }
                }
            }
            Hint("还款按到账金额分配。点记录查看原单和手续费。")
        } else Placeholder("暂无账期", "设置账单日或填写本期应还", "CreditCard", "设置账期") { s.open("account", key) }
    }
}

internal fun Book.dueNow(day: LocalDate): List<Pair<String, Cycle>> =
    accounts
        .filter { isCredit(it) }
        .mapNotNull { k ->
            val due = cycles(k, day)
            val bill =
                due.firstOrNull { it.due == day && it.remaining > 0L } ?: return@mapNotNull null
            k to bill
        }

@Composable
internal fun TodayCredit() {
    val b = bk
    val s = rz
    val today = LocalDate.now()
    val bills = remember(b, today) { b.dueNow(today) }
    SheetPage("今日还款", "暂不还", { s.pop() }) {
        if (bills.isEmpty()) Placeholder("今天没有待还账单", icon = "CircleCheck")
        for ((key, bill) in bills) {
            CardBox {
                MoneyOption(b.accountName(key), money(bill.remaining, b.hidden), "CreditCard")
                Line()
                Option("查看还款记录", icon = "List") {
                    val payments =
                        b.accountRows[key].orEmpty().filter { it.type == "还款" && it.to == key }
                    s.showList("还款记录", payments)
                }
                Row(Modifier.padding(12.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    CTA("修改金额", Modifier.weight(1f), secondary = true) {
                        s.prompt("本次还款金额", numeric = true) { v ->
                            val n = parseCents(v)
                            if (n == null || n !in 1..bill.remaining) s.say("请核对本期剩余应还")
                            else s.repay(key, bill, n)
                        }
                    }
                    CTA("记还款", Modifier.weight(1f)) { s.repay(key, bill) }
                }
            }
            Gap()
        }
        Hint("仅记录已发生的还款，核对账户与金额后点完成。")
    }
}
