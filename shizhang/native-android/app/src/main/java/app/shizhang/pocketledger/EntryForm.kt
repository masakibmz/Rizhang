package app.shizhang.pocketledger

import androidx.compose.runtime.*

internal class EntryForm(val draft: Draft) {
    var row by mutableStateOf(draft.row)
    var source by mutableStateOf(draft.source)
    var repeating by mutableStateOf(draft.repeating)
    var calculator by mutableStateOf(EntryAmount(if (row.amount > 0) decimal(row.original) else ""))
    var replace by mutableStateOf(row.amount > 0)
    var suggestion by mutableStateOf(draft.suggestion)
    var currency by mutableStateOf(row.currency)
    var quote by mutableStateOf(row.rate)
    var quoteStatus by mutableStateOf(if (quote != null) "已锁定" else "")
    var request by mutableIntStateOf(0)
    var fee by mutableLongStateOf(row.originalFee)
    var coupon by mutableLongStateOf(row.originalCoupon)
    var picked by
        mutableStateOf(
            draft.edit || repeating || source.isNotBlank() || row.from.isNotBlank() && row.move
        )
    var upward by mutableStateOf(false)
    var earmark by mutableStateOf(row.reserve != 0L)
    val drafts = mutableMapOf<String, KindDraft>()
    val pictures = mutableMapOf<String, ByteArray>()
    val scan = ScanRequest()
    val canCapture
        get() = !draft.edit && suggestion == null && row.ref.isEmpty()

    fun applyCapture(next: Bill, label: String): Boolean {
        if (
            !canCapture ||
                next.type !in listOf("支出", "收入", "退款") ||
                next.ref.isNotEmpty() ||
                next.original !in 1..MAX_MONEY ||
                next.currency != currency
        )
            return false
        row =
            next.copy(
                tags = row.tags.ifBlank { next.tags },
                flag = row.flag.ifBlank { next.flag },
                photos = row.photos,
                to = "",
            )
        source = label
        request++
        quote = next.rate
        quoteStatus = if (quote == null) "" else "已锁定"
        drafts.clear()
        calculator = EntryAmount(decimal(next.original))
        replace = true
        picked = true
        fee = next.originalFee
        coupon = next.originalCoupon
        repeating = false
        upward = false
        earmark = false
        return true
    }

    fun switchTo(type: String, b: Book, categoryFor: (String) -> String) {
        if (type == row.type) return
        clearSuggestion()
        drafts[row.type] = KindDraft(row, fee, coupon, picked)
        val old = drafts[type]
        if (old != null) {
            row =
                old.row.copy(
                    date = row.date,
                    photos = row.photos,
                    note = row.note,
                    tags = row.tags,
                    flag = row.flag,
                )
            fee = old.fee
            coupon = old.coupon
            picked = old.picked
            return
        }
        if (source.isNotBlank() && (type == "收入") == (row.type == "收入")) {
            row = row.copy(type = type)
            return
        }
        val transfer = type == "转账" || type == "还款"
        val income = type == "收入"
        val category = if (transfer) "" else categoryFor(if (income) "收入" else "支出")
        if (
            transfer &&
                row.move &&
                row.from.isNotEmpty() &&
                row.to.isNotEmpty() &&
                (type == "转账" || picked)
        ) {
            row = row.copy(type = type)
            return
        }
        val recipient =
            if (picked && b.isCredit(row.from)) row.from
            else b.accounts.filter(b::isCredit).singleOrNull().orEmpty()
        val from =
            when {
                type == "还款" ->
                    row.from.takeIf { (row.move || picked) && !b.isCredit(it) && it != recipient }
                        ?: b.defaultAccount
                            .takeUnless { it == recipient || b.isCredit(it) }
                            .orEmpty()
                transfer && row.from !in b.accounts -> b.accounts.firstOrNull().orEmpty()
                else -> row.from
            }
        val to =
            when (type) {
                "转账" -> b.accounts.firstOrNull { it != from }.orEmpty()
                "还款" -> recipient
                else -> ""
            }
        picked = source.isNotBlank()
        row = row.copy(type = type, category = category, sub = "", from = from, to = to)
        fee = 0
        coupon = 0
        if (!transfer && !picked && !draft.edit)
            row = row.copy(from = b.suggested(row.kind, category, ""))
    }

    fun clearSuggestion() {
        if (suggestion == null) return
        suggestion = null
        calculator = EntryAmount()
        replace = false
    }

    fun prepare(book: Book): Bill {
        require(!scan.reading) { "正在处理图片，请稍等片刻再保存" }
        require(calculator.op.isEmpty()) { "请先完成计算" }
        val direction = book.savingsDirection(row)
        return row.copy(
                data = row.data.patched("savingsFlow" to direction.takeIf { it != 0 && earmark })
            )
            .priced(
                calculator.result,
                if (row.move || draft.edit || repeating) fee else 0,
                coupon,
                currency,
                quote,
            )
    }
}

internal val Route.entryForm: EntryForm
    get() = retain("entryForm") { EntryForm(item as Draft) }

// Only the active capture and its direct owner can participate. A launcher
// shortcut has no owner, so it replaces the capture sheet with one editor.
internal fun NavigationStack.deliverCapture(page: Route, row: Bill, label: String): Boolean {
    if (page !== active.lastOrNull() || page.closing) return false
    val inline = page.name == "entry"
    if (!inline && page.name != "ocr" && page.name != "voice") return false
    val owner = if (inline) page else active.dropLast(1).lastOrNull()
    if (owner?.name == "entry") {
        if (!owner.entryForm.applyCapture(row, label)) return false
        if (!inline) pop()
    } else {
        if (active.any { it.name == "entry" }) return false
        pop()
        open(Route("entry", item = Draft(row, source = label)))
    }
    return true
}

internal class ScanRequest {
    var reading by mutableStateOf(false)
        private set

    suspend fun run(block: suspend () -> Unit) {
        if (reading) return
        reading = true
        try {
            block()
        } finally {
            reading = false
        }
    }
}

internal enum class VoiceHold {
    Idle,
    Inside,
    Outside,
    Waiting,
    Submit,
    Cancel;

    val holding
        get() = this == Inside || this == Outside

    fun move(inside: Boolean) = if (!holding) this else if (inside) Inside else Outside

    fun release(finalReady: Boolean) =
        when (this) {
            Inside -> if (finalReady) Submit else Waiting
            Outside -> Cancel
            else -> this
        }

    fun result() = if (this == Waiting) Submit else this
}
