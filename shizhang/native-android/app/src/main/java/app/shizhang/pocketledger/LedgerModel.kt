package app.shizhang.pocketledger

import java.math.BigDecimal
import java.math.BigInteger
import java.time.LocalDate
import java.time.LocalDateTime
import java.time.format.DateTimeFormatter
import java.time.format.ResolverStyle
import java.util.Locale
import java.util.UUID
import kotlin.math.abs
import org.json.JSONArray
import org.json.JSONObject

const val MAX_MONEY = 999_999_999_999L
const val FORMAT = "shizhang-v1"
const val BASE = "CNY"
val timestamp =
    DateTimeFormatter.ofPattern("uuuu-MM-dd HH:mm:ss", Locale.ROOT)
        .withResolverStyle(ResolverStyle.STRICT)

fun now(): String = LocalDateTime.now().format(timestamp)

fun today(): String = LocalDate.now().toString()

fun uuid(): String = UUID.randomUUID().toString().uppercase(Locale.ROOT)

fun isId(value: String) =
    value.length == 36 &&
        runCatching { UUID.fromString(value).toString().uppercase(Locale.ROOT) == value }
            .getOrDefault(false)

fun json(vararg pairs: Pair<String, Any?>) =
    JSONObject().apply { pairs.forEach { (k, v) -> if (v != null) put(k, v) } }

fun JSONObject.patched(vararg pairs: Pair<String, Any?>): JSONObject {
    val target = JSONObject()
    keys().forEach { target.put(it, get(it)) }
    pairs.forEach { (k, v) -> if (v == null) target.remove(k) else target.put(k, v) }
    return target
}

fun JSONObject.str(key: String, fallback: String = "") = (opt(key) as? String) ?: fallback

fun JSONObject.long(key: String, fallback: Long = 0) = (opt(key) as? Number)?.toLong() ?: fallback

fun JSONObject.flag(key: String, fallback: Boolean = false): Boolean =
    when (val v = opt(key)) {
        is Boolean -> v
        is Number -> v.toInt() != 0
        else -> fallback
    }

fun JSONObject.dict(key: String): JSONObject = optJSONObject(key) ?: JSONObject()

fun JSONObject.objects(key: String): List<JSONObject> =
    optJSONArray(key)?.let { a -> List(a.length()) { a.getJSONObject(it) } } ?: emptyList()

fun JSONObject.strings(key: String): List<String> =
    optJSONArray(key)?.let { a -> List(a.length()) { a.getString(it) } } ?: emptyList()

fun JSONArray.objects() = List(length()) { getJSONObject(it) }

fun Iterable<*>.array() = JSONArray().also { list -> forEach { list.put(it) } }

fun newBook() =
    json(
        "format" to FORMAT,
        "baseCurrency" to BASE,
        "revision" to 0,
        "displaySoundVersion" to 1,
        "budget" to 0,
        "rows" to JSONArray(),
        "history" to JSONArray(),
        "wallet" to JSONObject(),
        "balances" to JSONObject(),
        "fxRates" to JSONObject(),
        "account" to "",
        "theme" to "auto",
        "maskAmounts" to false,
        "muteEffects" to true,
    )

private val moneyPattern = Regex("""(?:\d{1,10}(?:\.\d{0,2})?|\.\d{1,2})""")

fun parseCents(value: String): Long? {
    val input = value.trim()
    if (!moneyPattern.matches(input)) return null
    return input.toBigDecimalOrNull()?.movePointRight(2)?.longValueExact()?.takeIf {
        it <= MAX_MONEY
    }
}

fun decimal(cents: Long) = BigDecimal.valueOf(cents, 2).toPlainString()

fun money(cents: Long, hidden: Boolean = false, sign: Boolean = true): String {
    if (hidden) return if (sign) "¥ ••••" else "••••"
    val digits = String.format(Locale.US, "%,.2f", BigDecimal.valueOf(cents, 2).abs())
    return (if (cents < 0) "−" else "") + (if (sign) "¥" else "") + digits
}

fun compact(cents: Long, hidden: Boolean = false) =
    when {
        hidden -> "•••"
        abs(cents) >= 10_000_000_000L -> String.format(Locale.US, "%.1f亿", cents / 10_000_000_000.0)
        abs(cents) >= 1_000_000L -> String.format(Locale.US, "%.1f万", cents / 1_000_000.0)
        else -> BigDecimal.valueOf(cents, 2).stripTrailingZeros().toPlainString()
    }

fun dayLabel(day: String) =
    when (day) {
        today() -> "今天"
        LocalDate.now().minusDays(1).toString() -> "昨天"
        LocalDate.now().plusDays(1).toString() -> "明天"
        else ->
            LocalDate.parse(day).let { d ->
                if (d.year == LocalDate.now().year) "${d.monthValue}月${d.dayOfMonth}日" else day
            }
    }

data class Rate(val rate: Long, val scale: Long, val updatedAt: String, val date: String = "") {
    init {
        require(
            rate in 1..MAX_MONEY &&
                scale in 1..100_000_000L &&
                scale.toString().matches(Regex("10*"))
        ) {
            "汇率无效"
        }
        LocalDateTime.parse(updatedAt, timestamp)
        if (date.isNotBlank()) LocalDate.parse(date)
    }

    fun toJson() =
        json(
            "rate" to rate,
            "scale" to scale,
            "updatedAt" to updatedAt,
            "date" to date.takeIf { it.isNotBlank() },
        )

    fun text(): String =
        BigDecimal.valueOf(rate)
            .divide(BigDecimal.valueOf(scale))
            .stripTrailingZeros()
            .toPlainString()

    fun convert(value: Long): Long {
        require(value in 0..MAX_MONEY) { "金额超出范围" }
        val result =
            (value.toBigInteger() * rate.toBigInteger() + (scale / 2).toBigInteger()) /
                scale.toBigInteger()
        require(result <= MAX_MONEY.toBigInteger()) { "折算后金额超出范围" }
        return result.toLong()
    }

    companion object {
        fun from(q: JSONObject) =
            Rate(q.long("rate"), q.long("scale"), q.str("updatedAt"), q.str("date"))

        fun parse(value: String, date: String = "", whenUpdated: String = now()): Rate? =
            runCatching {
                    require(value.trim().matches(Regex("""(?:\d{1,12}(?:\.\d{0,8})?|\.\d{1,8})""")))
                    val number = BigDecimal(value.trim()).stripTrailingZeros()
                    val digits = number.scale().coerceAtLeast(0)
                    Rate(
                        number.movePointRight(digits).longValueExact(),
                        BigInteger.TEN.pow(digits).toLong(),
                        whenUpdated,
                        date,
                    )
                }
                .getOrNull()
    }
}

val kinds = listOf("支出", "收入", "转账", "还款", "退款", "报销")

data class Bill(
    val id: String = uuid(),
    val type: String = "支出",
    val date: String = now(),
    val amount: Long = 0,
    val category: String = "餐饮",
    val sub: String = "",
    val from: String = "",
    val to: String = "",
    val note: String = "",
    val flag: String = "",
    val fee: Long = 0,
    val coupon: Long = 0,
    val tags: String = "",
    val ref: String = "",
    val currency: String = BASE,
    val original: Long = amount,
    val rate: Rate? = null,
    val originalFee: Long = fee,
    val originalCoupon: Long = coupon,
    val photos: List<String> = emptyList(),
    val data: JSONObject = JSONObject(),
) {
    val move
        get() = type == "转账" || type == "还款"

    val credit
        get() = type == "收入" || type == "退款"

    val kind
        get() = if (type == "收入") "收入" else "支出"

    val day
        get() = date.take(10)

    val time
        get() = date.substring(11, 16)

    val label
        get() = if (move || type == "退款") type else sub.ifEmpty { category.ifEmpty { type } }

    fun expense(budget: Boolean = false) =
        when {
            (if (budget) "预算" else "收支") in flag || type == "收入" -> 0L
            move -> fee
            type == "退款" -> -amount
            else -> amount
        }

    fun income() = if (type == "收入" && "收支" !in flag) amount else 0L

    fun flow(account: String): Long {
        if (account.isBlank()) return 0
        val debit = if (account == from) (if (credit) amount else -amount) else 0L
        return debit + (if (move && account == to) amount + coupon - fee else 0L)
    }

    // iOS savingsFlow describes a transfer which leaves funds at their
    // original custodian. It moves spending power, not physical net worth.
    val reserve
        get() =
            if (type == "转账")
                when (data.optInt("savingsFlow")) {
                    1 -> amount
                    -1 -> -amount
                    else -> 0L
                }
            else 0L

    val sourceKey
        get() = if (reserve > 0) from else to

    val targetKey
        get() = if (reserve > 0) to else from

    fun physicalFlow(key: String): Long =
        flow(key) + (if (reserve != 0L && sourceKey == key) reserve else 0L) -
            (if (reserve != 0L && targetKey == key) reserve else 0L)

    fun spendableFlow(key: String) =
        flow(key) - (if (reserve != 0L && targetKey == key) reserve else 0L)

    fun accountText(b: Book): String {
        val first = b.accountName(from).ifBlank { "未指定账户" }
        return when {
            move -> "$first → ${b.accountName(to)}"
            b.pending(this) -> "待报销 · $first"
            else -> first
        }
    }

    fun priced(raw: Long, rawFee: Long, rawCoupon: Long, unit: String, quote: Rate?): Bill {
        val q = if (unit == BASE) null else requireNotNull(quote) { "请先设置汇率" }
        val value = q?.convert(raw) ?: raw
        require(raw in 1..MAX_MONEY && value in 1..MAX_MONEY) { "请填写有效金额" }
        val cost = q?.convert(rawFee) ?: rawFee
        val discount = q?.convert(rawCoupon) ?: rawCoupon
        require(rawFee in 0..MAX_MONEY && rawCoupon in 0..MAX_MONEY && cost <= value + discount) {
            "请核对手续费和优惠券"
        }
        return copy(
            amount = value,
            fee = cost,
            coupon = discount,
            currency = unit,
            original = raw,
            originalFee = rawFee,
            originalCoupon = rawCoupon,
            rate = q,
        )
    }

    fun toJson(): JSONObject =
        data.patched(
            "id" to id,
            "origin" to data.str("origin", "local"),
            "date" to date,
            "type" to type,
            "amount" to amount,
            "category" to category,
            "sub" to sub,
            "from" to from,
            "to" to to,
            "fee" to fee,
            "coupon" to coupon,
            "note" to note,
            "flag" to flag,
            "tags" to tags,
            "image" to data.str("image"),
            "ref" to ref,
            "currency" to currency.takeUnless { it == BASE },
            "fxRate" to rate?.toJson(),
            "originalAmount" to original.takeIf { rate != null },
            "originalFee" to originalFee.takeIf { rate != null && it != 0L },
            "originalCoupon" to originalCoupon.takeIf { rate != null && it != 0L },
            "receiptPhotos" to photos.takeIf { it.isNotEmpty() }?.array(),
        )

    companion object {
        fun read(r: JSONObject): Bill =
            Bill(
                r.getString("id"),
                r.getString("type"),
                r.getString("date"),
                r.getLong("amount"),
                r.str("category"),
                r.str("sub"),
                r.str("from"),
                r.str("to"),
                r.str("note"),
                r.str("flag"),
                r.long("fee"),
                r.long("coupon"),
                r.str("tags"),
                r.str("ref"),
                r.str("currency", BASE),
                r.long("originalAmount", r.long("amount")),
                r.optJSONObject("fxRate")?.let(Rate::from),
                r.long("originalFee", r.long("fee")),
                r.long("originalCoupon", r.long("coupon")),
                r.strings("receiptPhotos"),
                r,
            )
    }
}

data class Totals(val expense: Long, val income: Long, val budget: Long) {
    val net
        get() = income - expense
}

fun Iterable<Bill>.sumBills(): Totals {
    var expense = 0L
    var income = 0L
    var budget = 0L
    for (r in this) {
        expense += r.expense()
        income += r.income()
        budget += r.expense(true)
    }
    return Totals(expense, income, budget)
}

class Book(val raw: JSONObject) {
    val rows = raw.objects("rows").map(Bill::read).sortedByDescending { it.date }
    val trash = raw.objects("trash").map(Bill::read).sortedByDescending { it.data.str("deletedAt") }
    val byId = rows.associateBy { it.id }
    val accountRows by lazy {
        val result = mutableMapOf<String, MutableList<Bill>>()
        rows.forEach { r ->
            if (r.from.isNotBlank()) result.getOrPut(r.from) { mutableListOf() }.add(r)
            if (r.to.isNotBlank() && r.to != r.from)
                result.getOrPut(r.to) { mutableListOf() }.add(r)
        }
        result
    }
    val activityCounts by lazy { accountRows.mapValues { it.value.size } }
    val years by lazy { rows.groupBy { it.date.take(4) } }
    val days by lazy { rows.groupBy { it.day } }
    val months by lazy { rows.groupBy { it.date.take(7) } }
    val revision = raw.long("revision")
    val hidden = raw.flag("maskAmounts")
    val muted = raw.flag("muteEffects", true)
    val budget = raw.long("budget")
    val rates = raw.dict("fxRates")
    val wallet = raw.dict("wallet")
    val balances = raw.dict("balances")
    val debts = raw.dict("debtBases")
    val removed = raw.strings("removedAccounts").toSet()
    val purged = raw.dict("purgedAccounts")
    fun unavailable(key: String) = key in removed || purged.has(key)
    val hiddenCards = raw.strings("hiddenCards").toSet()
    val excluded = raw.strings("worthExcluded").toSet()
    val goals = raw.objects("savingGoals")
    val plans = raw.objects("savingPlans")
    val journal = raw.objects("savingJournal")
    val allAccounts: List<String> by lazy {
        val names = linkedSetOf<String>()
        names += wallet.keys().asSequence()
        names += balances.keys().asSequence()
        names += debts.keys().asSequence()
        for (r in rows) {
            names.add(r.from)
            names.add(r.to)
        }
        names += removed
        names.remove("")
        names.removeAll { purged.has(it) }
        (raw.strings("cardOrder").filter { it in names } + names).distinct()
    }
    val accounts by lazy { allAccounts.filterNot { it in removed } }
    val cards by lazy { accounts.filterNot { it in hiddenCards } }
    val defaultAccount
        get() = raw.str("account").takeIf { it in accounts } ?: ""

    val flows by lazy {
        val result = mutableMapOf<String, Long>()
        for (r in rows) for (key in listOf(r.from, r.to).distinct()) if (key.isNotEmpty())
            result[key] = (result[key] ?: 0) + r.flow(key)
        result
    }
    private val reserves by lazy { rows.filter { it.reserve != 0L } }
    val retained by lazy {
        reserves.groupBy { it.sourceKey }.mapValues { (_, list) -> list.sumOf { it.reserve } }
    }
    val earmarked by lazy {
        reserves.groupBy { it.targetKey }.mapValues { (_, list) -> list.sumOf { it.reserve } }
    }

    fun physicalDelta(key: String) =
        (flows[key] ?: 0L) + (retained[key] ?: 0L) - (earmarked[key] ?: 0L)

    val held by lazy {
        journal.groupBy { it.str("account") }.mapValues { (_, v) -> v.sumOf { it.long("delta") } }
    }

    fun accountName(key: String) =
        if (purged.has(key)) purged.str(key) + "（已删除）"
        else wallet.dict(key).str("label").ifEmpty { key }

    fun accountType(key: String): Int =
        wallet
            .dict(key)
            .long(
                "type",
                when {
                    "信用卡" in key -> 2L
                    listOf("花呗", "白条", "分付", "月付").any { it in key } -> 4L
                    "现金" in key -> 3L
                    "微信" in key || "支付宝" in key -> 0L
                    else -> 1L
                },
            )
            .toInt()

    fun isCredit(key: String) = accountType(key) in listOf(2, 4)

    fun balance(key: String): Long? {
        val base = if (isCredit(key)) debts else balances
        return if (base.has(key)) base.long(key) + physicalDelta(key) else null
    }

    fun funds(key: String): Long? =
        balance(key)?.let {
            it - (held[key] ?: 0L) - (retained[key] ?: 0L) + (earmarked[key] ?: 0L)
        }

    fun spendable(key: String): Long? = funds(key)?.minus(earmarked[key] ?: 0L)

    fun knownBalances() = accounts.filterNot { it in excluded }.mapNotNull { balance(it) }

    fun goalSaved(id: String) = journal.filter { it.str("goal") == id }.sumOf { it.long("delta") }

    fun pending(r: Bill) =
        raw.dict("pendingExpenses").let { it.flag(r.id) || it.flag(r.data.str("localID")) }

    private val refundTotals by lazy {
        rows
            .filter { it.type == "退款" && it.ref.isNotEmpty() }
            .groupBy { it.ref }
            .mapValues { (_, items) -> items.sumOf { it.amount } }
    }

    fun refunded(id: String) = refundTotals[id] ?: 0L

    fun suggested(kind: String, category: String, sub: String): String {
        if (defaultAccount.isNotEmpty()) return defaultAccount
        return rows
            .asSequence()
            .filter {
                it.type == kind &&
                    it.category == category &&
                    it.from.isNotBlank() &&
                    !unavailable(it.from)
            }
            .maxWithOrNull(
                compareBy<Bill> { sub.isNotEmpty() && it.sub == sub }
                    .thenBy { it.data.long("accountUse") }
            )
            ?.from ?: accounts.firstOrNull().orEmpty()
    }

    fun categoryName(kind: String, parent: String, key: String): String {
        val scope = if (parent.isBlank()) kind else "$kind/$parent"
        return raw.dict("categoryPrefs").dict(scope).dict(key).str("name").ifEmpty { key }
    }

    fun label(r: Bill): String =
        when {
            r.move || r.type == "退款" -> r.type
            r.sub.isNotEmpty() -> categoryName(r.kind, r.category, r.sub)
            else -> categoryName(r.kind, "", r.category).ifBlank { r.type }
        }

    fun period(key: String) =
        when (key.length) {
            10 -> days[key].orEmpty()
            7 -> months[key].orEmpty()
            4 -> years[key].orEmpty()
            else -> rows.filter { it.date.startsWith(key) }
        }

    fun search(list: List<Bill>, query: String): List<Bill> {
        val q = query.trim()
        if (q.isEmpty()) return list
        return list.filter { r ->
            listOf(
                    r.date,
                    r.category,
                    r.sub,
                    r.type,
                    r.note,
                    r.from,
                    r.to,
                    r.tags,
                    r.accountText(this),
                    r.id,
                    r.flag,
                    categoryName(r.kind, "", r.category),
                    label(r),
                    decimal(r.amount),
                    decimal(r.original),
                    r.currency,
                )
                .any { it.contains(q, true) }
        }
    }
}
