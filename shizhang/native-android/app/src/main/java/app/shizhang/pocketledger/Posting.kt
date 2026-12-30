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

fun Book.savingsDirection(item: Bill): Int {
    if (
        item.type != "转账" ||
            item.from.isBlank() ||
            item.to.isBlank() ||
            isCredit(item.from) ||
            isCredit(item.to)
    )
        return 0
    return (if (accountType(item.to) == 5) 1 else 0) - (if (accountType(item.from) == 5) 1 else 0)
}

fun Book.savedPair(source: String, target: String) =
    rows
        .filter { it.reserve != 0L && it.sourceKey == source && it.targetKey == target }
        .sumOf { it.reserve }

fun Book.checkFunds(prior: Bill?, next: Bill?) = checkFunds(prior, next, emptyMap())

private fun Book.checkFunds(prior: Bill?, next: Bill?, released: Map<String, Long>) {
    if (next != null && next.reserve != 0L) {
        require(
            next.fee == 0L &&
                next.coupon == 0L &&
                savingsDirection(next) == next.reserve.compareTo(0L)
        ) {
            "请核对存款方向，留存不可附加手续费或优惠"
        }
    }
    for (r in listOfNotNull(prior, next).filter { it.reserve != 0L }) {
        fun value(item: Bill?) =
            if (item != null && item.sourceKey == r.sourceKey && item.targetKey == r.targetKey)
                item.reserve
            else 0L
        require(savedPair(r.sourceKey, r.targetKey) + value(next) - value(prior) >= 0L) {
            "该账户的留存不足，请核对取回记录"
        }
    }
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
            require(current + delta + (released[key] ?: 0) >= 0) { "「${accountName(key)}」可支配余额不足，请核对实际余额或换个账户" }
        }
    }
}

fun Book.post(item: Bill, editing: Boolean = false): JSONObject =
    postWithReleases(item, editing, Releases())

private fun Book.postWithReleases(item: Bill, editing: Boolean, releases: Releases): JSONObject {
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
    require(!unavailable(item.from) && !unavailable(item.to)) { "所选账户已删除" }
    checkFunds(prior, item, releases.amounts)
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
    row.put("statementID", paymentLink(item, prior))
    if (item.type != "转账" || item.reserve == 0L) row.remove("savingsFlow")
    val next = updatedRows(listOf(row) + releases.transfers + rows.filterNot { it.id == item.id }.map { it.data })
    if (releases.events.isNotEmpty()) {
        next.put("savingJournal", (releases.events + journal).sortedByDescending { it.str("date") }.array())
        val changes = releases.events.groupBy { it.str("goal") }.mapValues { (_, v) -> v.sumOf { it.long("delta") } }
        next.put("savingPlans", plans.map { plan ->
            val id = plan.str("goal")
            val target = goals.find { it.str("id") == id }?.long("target") ?: 0
            if (plan.flag("enabled") && target > 0 && goalSaved(id) + (changes[id] ?: 0L) >= target)
                plan.patched("enabled" to false, "reason" to "目标已达成")
            else plan
        }.array())
    }
    val creditKey = if (item.move) item.to else if (item.credit) item.from else ""
    if (creditKey.isNotEmpty() && !isCredit(creditKey) && !balances.has(creditKey)) {
        next.put("balances", balances.patched(creditKey to -(flows[creditKey] ?: 0L)))
    }
    return next
}

internal data class ReleaseSource(val goal: Boolean, val id: String, val name: String, val amount: Long)

internal data class Shortfall(
    val key: String, val need: Long, val actual: Long?, val payable: Long?,
    val sources: List<ReleaseSource>,
) {
    val deficit get() = if (actual != null && actual >= need && payable != null) need - payable else 0L
    val canRelease get() = deficit > 0 && sources.sumOf { it.amount } >= deficit
}

private fun Book.releaseSources(key: String, prior: Bill?, item: Bill) = buildList {
    if (key !in accounts || isCredit(key) || accountType(key) == 5) return@buildList
    val totals = journal.filter { it.str("account") == key }.groupBy { it.str("goal") }
    for (spec in goals.distinctBy { it.str("id") }) {
        val id = spec.str("id")
        val amount = totals[id].orEmpty().sumOf { it.long("delta") }
        if (amount > 0) add(ReleaseSource(true, id, spec.str("name"), amount))
    }
    val deposits = rows.filter { it.reserve != 0L && it.sourceKey == key }
        .groupBy { it.targetKey }.mapValues { (_, list) -> list.sumOf { it.reserve } }
    for (target in accounts.filter { accountType(it) == 5 }) {
        val saved = deposits[target] ?: continue
        fun pair(bill: Bill?) =
            if (bill?.sourceKey == key && bill.targetKey == target) bill.reserve else 0L
        val amount = minOf(saved, saved - pair(prior) + pair(item))
        if (amount > 0) add(ReleaseSource(false, target, accountName(target), amount))
    }
}

internal fun Book.shortfalls(item: Bill): List<Shortfall> {
    val prior = byId[item.id]
    return listOfNotNull(item.from, item.to, prior?.from, prior?.to).distinct().mapNotNull { key ->
        if (key.isBlank() || isCredit(key)) return@mapNotNull null
        val need = (prior?.spendableFlow(key) ?: 0L) - item.spendableFlow(key)
        val payable = spendable(key)
        if (need <= 0 || payable != null && payable >= need) return@mapNotNull null
        val actual = balance(key)
        Shortfall(key, need, actual, payable,
            if (actual != null && actual >= need) releaseSources(key, prior, item) else emptyList())
    }
}

private class Releases {
    val amounts = mutableMapOf<String, Long>()
    val transfers = mutableListOf<JSONObject>()
    val events = mutableListOf<JSONObject>()
}

// A proposal is tied to one immutable book and the exact reviewed draft.
// Recompute every cap and the automatic order before staging any photos.
internal class EntryProposal(val base: Book, item: Bill, val editing: Boolean = false) {
    private val prior = base.byId[item.id]
    private val photosOnly = editing && prior != null && item.reserve == prior.reserve &&
        item.copy(data = prior.data, photos = prior.photos) == prior
    val unchanged = photosOnly && prior?.photos == item.photos
    val issues = base.shortfalls(item)
    private val reviewed = item.toJson().toString()

    fun post(book: Book, current: Bill, choices: Map<String, List<ReleaseSource>>): JSONObject {
        require(book === base && reviewed == current.toJson().toString()) { "账本或金额已变化，请重新核对" }
        val fresh = book.shortfalls(current)
        require(fresh == issues && choices.keys == fresh.map { it.key }.toSet()) { "留存已变化，请重新核对" }
        if (photosOnly) {
            // Preserve the exact import, account-use order and existing statement links.
            return book.updatedRows(book.rows.map {
                if (it.id != current.id || unchanged) it.data
                else it.data.patched("receiptPhotos" to current.photos.takeIf { ids -> ids.isNotEmpty() }?.array())
            })
        }
        val releases = Releases()
        val date = now()
        for (issue in fresh) {
            val key = issue.key
            val selected = choices.getValue(key)
            require(issue.canRelease && (selected == issue.sources ||
                selected.size == 1 && selected.single() in issue.sources)) { "取回来源已变化，请重新核对" }
            var rest = issue.deficit
            for (source in selected) {
                val n = minOf(rest, source.amount)
                require(n in 1..MAX_MONEY) { "取回金额超出范围" }
                if (source.goal) {
                    releases.events += json("id" to uuid(), "goal" to source.id, "account" to key,
                        "delta" to -n, "date" to date, "plan" to "", "reason" to "")
                } else {
                    releases.transfers += Bill(type = "转账", category = "", from = source.id, to = key,
                        date = date, amount = n, data = json("savingsFlow" to -1)).toJson()
                }
                rest -= n
                if (rest == 0L) break
            }
            require(rest == 0L) { "该来源不足以补满差额" }
            releases.amounts[key] = issue.deficit
        }
        return book.postWithReleases(current, editing, releases)
    }
}

internal fun Book.undoPosting(prior: Book, published: Book): JSONObject {
    require(this === published) { "账本已变化，未撤销" }
    val clocks = updatedRows(prior.rows.map { it.data }, prior.trash.map { it.data }).dict("syncVersions")
    return prior.raw.patched("syncVersions" to clocks)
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

// An old account keeps its ledger key. A replacement only shares the
// display title, including when that title was the old key itself.
internal fun Book.freshAccountKey(title: String): String {
    var key = title
    var n = 1
    val taken = allAccounts.toSet() + accounts.map(::accountName)
    while (key in taken || purged.has(key)) key = "$title（${++n}）"
    return key
}

internal fun Book.restoredTitle(key: String): String {
    val used = accounts.map(::accountName).toSet()
    val base = accountName(key)
    if (base !in used) return base
    var n = 1
    while (true) {
        val tail = if (n == 1) "（已恢复）" else "（已恢复$n）"
        val next = base.take(40 - tail.length).trimEnd() + tail
        if (next !in used) return next
        n++
    }
}

fun Book.saveAccount(
    id: String?,
    title: String,
    definition: JSONObject,
    actual: Long?,
): JSONObject {
    val name = title.trim()
    val key = id ?: freshAccountKey(name)
    require(
        name.length in 1..40 &&
            name.isNotBlank() &&
            accounts.none { it != id && accountName(it) == name }
    ) {
        "请填写不重复的账户名称"
    }
    require(id == null || key in accounts)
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
    require(if (remove) key in accounts else key in removed) { "账户已变化，请重新选择" }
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
    val restored = if (remove) wallet else {
        val label = restoredTitle(key)
        val spec = wallet.dict(key).patched("label" to label.takeUnless { it == key })
        wallet.patched(key to spec)
    }
    return raw.patched(
        "wallet" to restored,
        "removedAccounts" to (if (remove) removed + key else removed - key).array(),
        "account" to if (remove && defaultAccount == key) "" else raw.str("account"),
        "savingPlans" to plansNow.array(),
    )
}

internal fun Book.purgeRemovedAccount(key: String): JSONObject {
    require(key in removed && !purged.has(key)) { "该账户已恢复或删除" }
    require(listOf(held, retained, earmarked).all { (it[key] ?: 0L) == 0L }) {
        "该账户仍有关联的留存金额，请先恢复账户并取回留存"
    }
    val referenced = key in accountRows || key in setOf("微信支付", "支付宝", "招商银行", "现金") ||
        trash.any { it.from == key || it.to == key } || journal.any { it.str("account") == key } ||
        raw.objects("adjustments").any { it.str("account") == key }
    return raw.patched(
        "purgedAccounts" to if (referenced) purged.patched(key to accountName(key)) else purged,
        "removedAccounts" to (removed - key).array(),
        "wallet" to wallet.patched(key to null),
        "balances" to balances.patched(key to null),
        "debtBases" to debts.patched(key to null),
        "cardOrder" to raw.strings("cardOrder").filterNot { it == key }.array(),
        "hiddenCards" to (hiddenCards - key).array(),
        "worthExcluded" to (excluded - key).array(),
        "account" to raw.str("account").takeUnless { it == key }.orEmpty(),
        "savingPlans" to plans.filterNot { it.str("account") == key }.array(),
    )
}

// Restore only the fields changed by setRemoved. Never rewind transactions
// or synchronization clocks, and reject an undo after any intervening write.
internal fun Book.restoreWalletRemoval(prior: Book, published: Book): JSONObject {
    require(this === published && prior.revision + 1 == revision &&
        (removed - prior.removed).size == 1) { "账本已变化，未撤销" }
    return raw.patched(
        "removedAccounts" to prior.raw.optJSONArray("removedAccounts"),
        "account" to prior.raw.str("account"),
        "savingPlans" to prior.raw.optJSONArray("savingPlans"),
    )
}

fun Book.goalChange(goal: String, key: String, delta: Long, date: String = now()): JSONObject {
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
            "date" to date,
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

data class Cycle(
    val end: LocalDate,
    val due: LocalDate,
    val amount: Long,
    val paid: Long,
    val id: String = "auto:$end",
    val purchases: List<String> = emptyList(),
    val applied: Map<String, Long> = emptyMap(),
) {
    val remaining
        get() = (amount - paid).coerceAtLeast(0)
}

fun YearMonth.dayClamped(n: Int) = atDay(n.coerceIn(1, lengthOfMonth()))

private fun LocalDate.cycleEnd(close: Int): LocalDate {
    val m = YearMonth.from(this)
    return m.dayClamped(close).takeIf { it >= this } ?: m.plusMonths(1).dayClamped(close)
}

internal fun Book.paymentLink(item: Bill, prior: Bill?): String? {
    if (item.type != "还款" || !isCredit(item.to)) return null
    val rule = wallet.dict(item.to).dict("statement")
    val same = prior?.type == "还款" && prior.to == item.to
    val old = prior?.data?.str("statementID").orEmpty()
    if (rule.flag("automatic")) {
        if (
            same &&
                old.isNotBlank() &&
                !old.startsWith("auto:") &&
                rule.str("automaticSince").isNotBlank()
        )
            return old.takeIf { old != rule.str("id") || item.day >= rule.str("since") }
        if (item.day < rule.str("automaticSince")) return null
        val day = LocalDate.parse(item.day)
        return cycles(item.to, day, prior?.id).firstOrNull { it.remaining > 0 }?.id
            ?: "auto:${day.cycleEnd(rule.optInt("day"))}"
    }
    if (
        same &&
            (item.date == prior?.date || prior?.data?.str("origin") == "qianji" && old.isBlank())
    )
        return old.ifBlank { null }
    return rule.str("id").takeIf {
        it.isNotBlank() && rule.long("amount") > 0 && item.day >= rule.str("since")
    }
}

private class CycleBuilder(val end: LocalDate, val due: LocalDate, val id: String = "auto:$end") {
    var amount = 0L
    var paid = 0L
    val charges = mutableListOf<String>()
    val payments = linkedMapOf<String, Long>()

    fun apply(value: Long, row: Bill?): Long {
        val taken = minOf(amount - paid, value)
        if (taken > 0 && row != null) payments[row.id] = taken
        paid += taken
        return value - taken
    }

    fun build() = Cycle(end, due, amount, paid, id, charges.toList(), payments.toMap())
}

fun Book.cycles(
    key: String,
    at: LocalDate = LocalDate.now(),
    exclude: String? = null,
): List<Cycle> {
    val rule = wallet.dict(key).dict("statement")
    val closing = rule.optInt("day")
    val payment = rule.optInt("dueDay")
    val auto = rule.flag("automatic") && closing in 1..31 && payment in 1..31
    val since = rule.str("automaticSince")
    val prior = rule.strings("priorDayRows").toHashSet()
    val history = accountRows[key].orEmpty().asReversed()
    val periods = mutableListOf<CycleBuilder>()
    val manual = rule.str("id")
    val asOf = at.toString()
    if (rule.has("due") && (!auto || rule.long("amount") > 0 && since.isNotEmpty())) {
        val due = runCatching { LocalDate.parse(rule.str("due")) }.getOrNull()
        if (due != null) {
            val end =
                runCatching { LocalDate.parse(if (auto) since else rule.str("since")) }
                    .getOrDefault(minOf(due, at))
            val bill = CycleBuilder(end, due, if (auto) "auto:manual:$manual" else manual)
            bill.amount = rule.long("amount").coerceAtLeast(0)
            if (manual.isNotBlank())
                for (r in history) if (
                    r.id != exclude &&
                        r.type == "还款" &&
                        r.to == key &&
                        r.day <= asOf &&
                        r.data.str("statementID") == manual
                )
                    bill.apply(r.flow(key).coerceAtLeast(0), r)
            if (end <= at) periods += bill
        }
    }
    if (!auto) return periods.map { it.build() }
    val origins = mutableMapOf<String, CycleBuilder>()
    var open: CycleBuilder? = null
    var surplus = 0L
    var first = 0
    for (r in history) {
        if (r.day > asOf) break
        if (r.id == exclude || r.day < since || r.reserve != 0L) continue
        if (r.day == since && (r.id in prior || r.data.str("localID") in prior)) continue
        val pay = r.type == "还款" && r.to == key
        val link = r.data.str("statementID")
        if (pay && since.isNotBlank() && link.isNotEmpty() && !link.startsWith("auto:")) continue
        var delta = r.flow(key)
        if (delta == 0L) continue
        val date = LocalDate.parse(r.day)
        if (open == null || date > open.end) {
            val end = date.cycleEnd(closing)
            val month = YearMonth.from(end)
            val due =
                month.dayClamped(payment).takeIf { it > end }
                    ?: month.plusMonths(1).dayClamped(payment)
            open = CycleBuilder(end, due)
            periods += open
        }
        if (!pay) open.charges += r.id
        if (delta < 0) {
            open.amount -= delta
            surplus = open.apply(surplus, null)
            if (r.type == "支出") {
                origins[r.id] = open
                if (r.data.str("localID").isNotBlank()) origins[r.data.str("localID")] = open
            }
        } else {
            if (r.type == "退款" && r.ref.isNotBlank())
                delta = origins[r.ref]?.apply(delta, null) ?: delta
            while (delta > 0 && first < periods.size) {
                val p = periods[first]
                delta = p.apply(delta, r.takeIf { pay })
                if (p == open || p.amount > p.paid) break
                first++
            }
            surplus += delta
        }
    }
    return periods
        .filter { it.amount > 0 || it.charges.isNotEmpty() || it.payments.isNotEmpty() }
        .map { it.build() }
}
