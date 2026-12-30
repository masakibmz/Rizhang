package app.shizhang.pocketledger

import java.time.LocalDate

data class PaymentSuggestion(
    val card: String,
    val cycle: Cycle,
    val amount: Long,
    val day: String = today(),
    val dueToday: Boolean = false,
) {
    fun validate(book: Book, row: Bill) {
        val current =
            if (dueToday) book.dueCycle(card, LocalDate.parse(day))
            else book.cycles(card).firstOrNull { it.id == cycle.id }
        val reminder = dueToday && cycle.amount == 0L
        require(
            day == today() &&
                row.day == day &&
                row.type == "还款" &&
                row.to == card &&
                card in book.accounts &&
                book.isCredit(card) &&
                row.currency == BASE &&
                current?.due == cycle.due &&
                current.id == cycle.id &&
                current.remaining == cycle.remaining &&
                amount in 1..(if (reminder) MAX_MONEY else current.remaining) &&
                row.flow(card) == amount &&
                book.paymentLink(row, null) == (if (reminder) null else cycle.id)
        ) {
            "账期、还款金额或日期已变化，请重新核对"
        }
        if (dueToday) {
            require(
                cycle.due == LocalDate.parse(day) &&
                    row.from in book.accounts &&
                    !book.isCredit(row.from) &&
                    row.from != card
            ) {
                "请选择可用的付款账户"
            }
        }
    }
}

internal fun Book.repeatDraft(row: Bill) =
    Draft(
        Bill(
            type = row.type,
            category = row.category,
            sub = row.sub,
            amount = row.amount,
            currency = row.currency,
            original = row.original,
            fee = row.fee,
            coupon = row.coupon,
            originalFee = row.originalFee,
            originalCoupon = row.originalCoupon,
            from = row.from.takeUnless(::unavailable).orEmpty(),
            to = row.to.takeUnless(::unavailable).orEmpty(),
            note = row.note,
            tags = row.tags,
            flag = row.flag,
            data = json("savingsFlow" to row.data.opt("savingsFlow")),
        ),
        repeating = true,
    )

internal fun RzState.confirmFunding(
    page: Route,
    proposal: EntryProposal,
    item: Bill,
    swap: (() -> Unit)?,
    context: String = "",
    ready: (Map<String, List<ReleaseSource>>) -> Unit,
) {
    val selected = linkedMapOf<String, List<ReleaseSource>>()
    val mask = proposal.base.hidden && context.isEmpty()
    fun next() {
        if (stack.lastOrNull() !== page || book !== proposal.base) {
            say("账本已变化，未取回存钱，请重新核对")
            return
        }
        val issue = proposal.issues.getOrNull(selected.size)
        if (issue == null) {
            try {
                ready(selected.toMap())
            } catch (e: Exception) {
                error(e)
            }
            return
        }
        val sources = issue.sources
        val key = issue.key
        val name = context.ifEmpty { book.accountName(key) }
        val actual = issue.actual
        val deficit = issue.deficit
        val gap = if (mask) "差额" else " " + money(deficit) + " "
        val explanation =
            when {
                actual == null -> "余额未填写\n$name · 请先填写余额"
                deficit <= 0 ->
                    "实际余额不足\n$name · 实际余额 ${money(actual, mask)}，本次需扣 ${money(issue.need, mask)}"
                else ->
                    "可支配余额不足\n$name · 实际余额 ${money(actual, mask)}，已存留存 ${money(actual - issue.payable!!, mask)}\n" +
                        "当前可支配 ${money(issue.payable, mask)}，本次还差 ${money(deficit, mask)}" +
                        if (issue.canRelease) "" else "\n请先在钱包核对并取回相关留存。"
            }
        val sourceName = sources.singleOrNull()?.let { "「${it.name}」" } ?: "存钱"
        val release = "从${sourceName}取回${gap}并" + if (item.type == "还款") "记还款" else "记账"
        val actions = buildList {
            if (issue.canRelease) add(release)
            if (swap != null && key == item.from) add("更换账户")
            if (deficit <= 0 && key in book.accounts) add(if (actual == null) "填写余额" else "修改余额")
            add("取消")
        }
        fun select(list: List<ReleaseSource>) {
            selected[key] = list
            next()
        }
        choose(
            Choice(explanation, actions) { action ->
                when (action) {
                    "取消" -> Unit
                    "更换账户" -> swap?.invoke()
                    "填写余额",
                    "修改余额" -> open("reconcile", key)
                    release ->
                        if (sources.size == 1) select(sources)
                        else {
                            val options = sources.indices.map { it.toString() } + "auto"
                            choose(
                                Choice(
                                    "选择取回来源",
                                    options,
                                    show = { index ->
                                        if (index == "auto") "按列表顺序自动扣满$gap"
                                        else
                                            sources[index.toInt()].let {
                                                (if (it.goal) "目标" else "存款") +
                                                    " · " +
                                                    it.name +
                                                    "  " +
                                                    money(it.amount, mask)
                                            }
                                    },
                                    enabled = {
                                        it == "auto" || sources[it.toInt()].amount >= deficit
                                    },
                                ) {
                                    select(
                                        if (it == "auto") sources else listOf(sources[it.toInt()])
                                    )
                                }
                            )
                        }
                }
            }
        )
    }
    next()
}
