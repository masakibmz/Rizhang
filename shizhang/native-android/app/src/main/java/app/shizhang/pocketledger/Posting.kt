package app.shizhang.pocketledger

import java.time.LocalDate
import java.time.LocalDateTime
import java.time.YearMonth
import org.json.JSONObject

/** Local updates use the same deletion cycles as the iOS sync format. */
fun Book.updatedRows(
    live: List<JSONObject>,
    deleted: List<JSONObject> = trash.map { it.data },
): JSONObject {
    val before = (rows + trash).associateBy { it.id }
    val clocks = raw.dict("syncVersions").patched()
    val present = hashSetOf<String>()
    val ticks = System.currentTimeMillis()
    val whenDeleted = now()
    fun bump(id: String, row: JSONObject?) {
        val old = before[id]
        if (row != null && row === old?.data) return
        val previous = clocks.dict(id)
        val gone = row == null || row.has("deletedAt")
        val lastCycle = previous.long("cycle", if (old?.data?.has("deletedAt") == true) 1 else 0)
        val cycle = lastCycle + (if ((lastCycle % 2 == 1L) != gone) 1 else 0)
        val deletedAt =
            if (gone)
                row?.str("deletedAt")
                    ?: old?.data?.str("deletedAt")?.ifEmpty { whenDeleted }
                    ?: whenDeleted
            else null
        clocks.put(
            id,
            json(
                "updatedAt" to maxOf(ticks, previous.long("updatedAt") + 1),
                "revision" to revision + 1,
                "changedIn" to revision + 1,
                "cycle" to cycle,
                "event" to uuid(),
                "deletedAt" to deletedAt,
                "purged" to if (row == null) 1 else null,
            ),
        )
    }
    for (group in listOf(live, deleted)) for (row in group) {
        val id = row.getString("id")
        require(present.add(id)) { "账单编号冲突" }
        bump(id, row)
    }
    for (id in before.keys) if (id !in present) bump(id, null)
    return raw.patched(
        "rows" to live.sortedByDescending { it.str("date") }.array(),
        "trash" to deleted.array(),
        "syncVersions" to clocks,
    )
}

fun Book.checkFunds(prior: Bill?, next: Bill?) {
    val keys =
        listOfNotNull(prior?.from, prior?.to, next?.from, next?.to)
            .filter { it.isNotEmpty() }
            .distinct()
    for (key in keys) {
        val delta = (next?.spendableFlow(key) ?: 0) - (prior?.spendableFlow(key) ?: 0)
        val current = spendable(key)
        val incoming =
            (if (next?.targetKey == key) next.reserve else 0L) -
                (if (prior?.targetKey == key) prior.reserve else 0L)
        require((earmarked[key] ?: 0L) + incoming >= 0) { "请先核对关联的存款取回记录" }
        if (delta < 0 && current != null && !isCredit(key)) {
            require(current + delta >= 0) { "「${accountName(key)}」可支配余额不足，请核对实际余额或换个账户" }
        }
    }
}

fun Book.post(item: Bill, editing: Boolean = false): JSONObject {
    val prior = byId[item.id]
    require((prior != null) == editing && trash.none { it.id == item.id }) { "账单已变化，请重新打开" }
    require(item.amount in 1..MAX_MONEY && item.fee <= item.amount + item.coupon) { "请核对金额和手续费" }
    if (item.move) {
        require(item.from.isNotBlank() && item.to.isNotBlank()) { "请选择转出和转入账户" }
        require(item.from != item.to) { "转出和转入账户不能相同" }
        require(item.amount + item.coupon > item.fee) { "到账金额必须大于零" }
    } else require(item.to.isEmpty()) { "请核对收款账户" }
    if (item.type == "退款" && item.ref.isNotEmpty()) {
        val parent = byId[item.ref]
        require(parent != null && parent.type == "支出") { "没有找到原支出" }
        require(item.amount + refunded(item.ref) - (prior?.amount ?: 0) <= parent.amount) {
            "超出可退金额"
        }
    }
    val returns = refunded(item.id)
    require(returns == 0L || (item.type == "支出" && item.amount >= returns)) { "已有退款，请先核对原支出" }
    require(item.from !in removed && item.to !in removed) { "所选账户已删除" }
    checkFunds(prior, item)
    val row =
        item
            .toJson()
            .patched(
                "accountUse" to revision + 1,
                "edited" to
                    if (editing && (item.data.str("origin") == "qianji" || item.data.has("sent")))
                        true
                    else item.data.opt("edited"),
            )
    if (item.type != "还款") row.remove("statementID")
    if (item.type != "转账" || item.from != prior?.from || item.to != prior.to)
        row.remove("savingsFlow")
    val next = updatedRows(listOf(row) + rows.filterNot { it.id == item.id }.map { it.data })
    val creditKey = if (item.move) item.to else if (item.credit) item.from else ""
    if (creditKey.isNotEmpty() && !isCredit(creditKey) && !balances.has(creditKey)) {
        next.put("balances", balances.patched(creditKey to -(flows[creditKey] ?: 0L)))
    }
    return next
}

fun Book.moveToTrash(id: String, at: String = now()): JSONObject {
    val found = requireNotNull(byId[id]) { "账单已变化，请重新打开" }
    val keys = listOf(found.id, found.data.str("localID")).filter { it.isNotBlank() }
    require((rows + trash).none { it.ref in keys }) { "请先处理关联退款或报销" }
    checkFunds(found, null)
    val idx = rows.indexOf(found)
    val position =
        json(
            "index" to idx,
            "previous" to rows.getOrNull(idx - 1)?.id.orEmpty(),
            "next" to rows.getOrNull(idx + 1)?.id.orEmpty(),
        )
    val deleted = found.data.patched("deletedAt" to at, "trashPosition" to position)
    return updatedRows(
        rows.filterNot { it.id == id }.map { it.data },
        listOf(deleted) + trash.map { it.data },
    )
}

fun Bill.expired(at: LocalDateTime = LocalDateTime.now()) =
    !LocalDateTime.parse(data.str("deletedAt"), timestamp).plusDays(30).isAfter(at)

fun Book.recover(id: String): JSONObject {
    val r = trash.first { it.id == id }
    require(!r.expired()) { "已超过 30 天保留期" }
    require(r.from !in removed && r.to !in removed) { "请先恢复相关账户" }
    if (r.type == "退款" && r.ref.isNotEmpty())
        require(
            byId[r.ref]?.let { it.type == "支出" && refunded(it.id) + r.amount <= it.amount } == true
        ) {
            "请核对原支出"
        }
    checkFunds(null, r)
    val items = rows.map { it.data }.toMutableList()
    val pos = r.data.dict("trashPosition").optInt("index", 0).coerceIn(0, items.size)
    items.add(pos, r.data.patched("deletedAt" to null, "trashPosition" to null))
    return updatedRows(items, trash.filterNot { it.id == id }.map { it.data })
}

fun Book.purge(ids: Set<String>): JSONObject {
    val marks = raw.dict("pendingExpenses").patched()
    trash
        .filter { it.id in ids }
        .forEach {
            marks.remove(it.id)
            marks.remove(it.data.str("localID"))
        }
    return updatedRows(rows.map { it.data }, trash.filterNot { it.id in ids }.map { it.data })
        .put("pendingExpenses", marks)
}

fun Book.markPending(r: Bill): JSONObject {
    require(r.type == "支出" && r.id in byId)
    val key = r.data.str("localID").ifEmpty { r.id }
    return raw.patched(
        "pendingExpenses" to
            raw.dict("pendingExpenses").patched(r.id to null, key to if (pending(r)) null else true)
    )
}

fun Book.saveAccount(
    id: String?,
    title: String,
    definition: JSONObject,
    actual: Long?,
): JSONObject {
    val name = title.trim()
    val key = id ?: name
    require(
        name.length in 1..40 &&
            name.isNotBlank() &&
            allAccounts.none { it != id && (it == name || accountName(it) == name) }
    ) {
        "请填写不重复的账户名称"
    }
    require(id == null || key in allAccounts)
    val credit = definition.optInt("type") in listOf(2, 4)
    val stored = wallet.dict(key)
    val protectAmount = hidden && id != null && balance(key) != null
    val protectLimit = hidden && id != null && stored.has("creditLimit")
    if (protectAmount || protectLimit) {
        require(credit == isCredit(key)) { "请先显示金额，再切换账户类型" }
    }
    val effective = if (protectAmount) balance(key) else actual
    require(
        protectAmount ||
            effective == null ||
            (effective in -MAX_MONEY..MAX_MONEY && (credit || effective >= 0))
    ) {
        "余额超出范围"
    }
    val reserved = (held[key] ?: 0L) + (retained[key] ?: 0L)
    if (reserved > 0)
        require(!credit && effective != null && effective >= reserved) { "请先取回存钱目标中留存的金额" }
    val fields =
        definition.patched(
            "label" to name.takeIf { it != key },
            "worthSince" to definition.str("worthSince").ifEmpty { today() },
        )
    if (protectLimit) fields.put("creditLimit", stored.get("creditLimit"))
    val asset = if (protectAmount) balances else balances.patched(key to null)
    val debt = if (protectAmount) debts else debts.patched(key to null)
    if (!protectAmount && actual != null)
        (if (credit) debt else asset).put(key, actual - physicalDelta(key))
    return raw.patched(
        "wallet" to wallet.patched(key to fields),
        "balances" to asset,
        "debtBases" to debt,
        "removedAccounts" to (removed - key).array(),
        "cardOrder" to (if (id == null) listOf(key) + allAccounts else allAccounts).array(),
    )
}

fun Book.calibrate(key: String, actual: Long): JSONObject {
    require(key in accounts && actual in -MAX_MONEY..MAX_MONEY && (actual >= 0 || isCredit(key))) {
        "请核对余额"
    }
    val prior = balance(key)
    require(actual != prior) { "金额未发生变化" }
    if (!isCredit(key))
        require(actual >= (held[key] ?: 0L) + (retained[key] ?: 0L)) { "余额不足以覆盖目标留存" }
    val event =
        json(
            "id" to uuid(),
            "account" to key,
            "before" to (prior ?: 0L),
            "after" to actual,
            "delta" to actual - (prior ?: 0L),
            "known" to if (prior != null) 1 else 0,
            "credit" to if (isCredit(key)) 1 else 0,
            "date" to now(),
        )
    val field = if (isCredit(key)) "debtBases" else "balances"
    return raw.patched(
        field to raw.dict(field).patched(key to actual - physicalDelta(key)),
        "adjustments" to (listOf(event) + raw.objects("adjustments")).array(),
    )
}

fun Book.setRemoved(key: String, remove: Boolean): JSONObject {
    require(
        !remove ||
            ((held[key] ?: 0L) == 0L && (retained[key] ?: 0L) == 0L && (earmarked[key] ?: 0L) == 0L)
    ) {
        "请先取回该账户存入的目标金额"
    }
    val plansNow =
        plans.map {
            if (remove && it.str("account") == key)
                it.patched("enabled" to false, "reason" to "来源账户已删除")
            else it
        }
    return raw.patched(
        "removedAccounts" to (if (remove) removed + key else removed - key).array(),
        "account" to if (remove && defaultAccount == key) "" else raw.str("account"),
        "savingPlans" to plansNow.array(),
    )
}

fun Book.goalChange(goal: String, key: String, delta: Long): JSONObject {
    val spec = goals.first { it.str("id") == goal }
    require(key in accounts && !isCredit(key) && delta != 0L)
    val total = goalSaved(goal)
    if (delta > 0) {
        require(delta <= (spendable(key) ?: 0L)) { "可支配余额不足" }
        require(spec.long("target") == 0L || delta <= spec.long("target") - total) { "金额超过目标剩余额度" }
    } else
        require(
            -delta <=
                journal
                    .filter { it.str("goal") == goal && it.str("account") == key }
                    .sumOf { it.long("delta") }
        ) {
            "超过该来源可取回金额"
        }
    val event =
        json(
            "id" to uuid(),
            "goal" to goal,
            "account" to key,
            "delta" to delta,
            "date" to now(),
            "plan" to "",
            "reason" to "",
        )
    val nextPlans =
        plans.map {
            if (
                it.str("goal") == goal &&
                    spec.long("target") > 0 &&
                    total + delta >= spec.long("target")
            )
                it.patched("enabled" to false, "reason" to "目标已达成")
            else it
        }
    return raw.patched(
        "savingJournal" to (listOf(event) + journal).array(),
        "savingPlans" to nextPlans.array(),
    )
}

fun Book.runDuePlans(at: String = now()): JSONObject? {
    val queue = plans.toMutableList()
    val spent = mutableMapOf<String, Long>()
    val added = mutableMapOf<String, Long>()
    val events = mutableListOf<JSONObject>()
    while (events.size < 512) {
        val p =
            queue
                .filter {
                    it.flag("enabled") && it.str("next").isNotEmpty() && it.str("next") <= at
                }
                .minByOrNull { it.str("next") } ?: break
        val due = p.str("next")
        val d = LocalDateTime.parse(due, timestamp)
        val key = p.str("account")
        val uid = p.str("goal")
        val target = goals.find { it.str("id") == uid }?.long("target")
        val rest =
            if (target == null) 0L
            else if (target == 0L) MAX_MONEY else target - goalSaved(uid) - (added[uid] ?: 0L)
        var value = minOf(p.long("amount"), rest.coerceAtLeast(0))
        val reason =
            when {
                target == null || key !in accounts || isCredit(key) -> "请核对目标及来源账户"
                rest <= 0 -> "目标已达成"
                (spendable(key) ?: 0) - (spent[key] ?: 0) < value -> "可支配余额不足，本次已跳过"
                else -> ""
            }
        if (reason.isNotEmpty()) value = 0
        spent[key] = (spent[key] ?: 0) + value
        added[uid] = (added[uid] ?: 0) + value
        val next =
            when (p.optInt("cycle")) {
                1 -> d.plusDays(1)
                2 -> d.plusWeeks(1)
                3 ->
                    d.plusMonths(1).let {
                        it.withDayOfMonth(
                            minOf(
                                it.toLocalDate().lengthOfMonth(),
                                p.str("first").substring(8, 10).toInt(),
                            )
                        )
                    }
                else -> null
            }
        queue[queue.indexOf(p)] =
            p.patched(
                "last" to due,
                "next" to next?.format(timestamp).orEmpty(),
                "enabled" to
                    (next != null &&
                        key in accounts &&
                        !isCredit(key) &&
                        target != null &&
                        rest > value),
                "reason" to reason,
            )
        events.add(
            json(
                "id" to uuid(),
                "account" to key,
                "goal" to uid,
                "plan" to p.str("id"),
                "delta" to value,
                "date" to due,
                "reason" to reason,
            )
        )
    }
    if (events.isEmpty()) return null
    return raw.patched(
        "savingPlans" to queue.array(),
        "savingJournal" to (events.asReversed() + journal).array(),
    )
}

data class Cycle(val end: LocalDate, val due: LocalDate, val amount: Long, val paid: Long) {
    val remaining
        get() = (amount - paid).coerceAtLeast(0)
}

fun YearMonth.dayClamped(n: Int) = atDay(n.coerceIn(1, lengthOfMonth()))

fun Book.cycles(key: String, at: LocalDate = LocalDate.now()): List<Cycle> {
    val rule = wallet.dict(key).dict("statement")
    val closing = rule.optInt("day")
    val payment = rule.optInt("dueDay")
    if (!rule.flag("automatic") || closing !in 1..31 || payment !in 1..31) return emptyList()
    val charges = sortedMapOf<LocalDate, Long>()
    var available = 0L
    for (r in rows.asReversed()) {
        val day = LocalDate.parse(r.day)
        if (day > at || r.day < rule.str("automaticSince")) continue
        val delta = r.flow(key)
        if (delta == 0L) continue
        val month = YearMonth.from(day)
        val end =
            month.dayClamped(closing).takeIf { it >= day }
                ?: month.plusMonths(1).dayClamped(closing)
        if (delta < 0) charges[end] = (charges[end] ?: 0L) - delta else available += delta
    }
    return charges.map { (end, amount) ->
        val month = YearMonth.from(end)
        val due =
            month.dayClamped(payment).takeIf { it > end } ?: month.plusMonths(1).dayClamped(payment)
        val paid = available.coerceIn(0L, amount)
        available -= paid
        Cycle(end, due, amount, paid)
    }
}
