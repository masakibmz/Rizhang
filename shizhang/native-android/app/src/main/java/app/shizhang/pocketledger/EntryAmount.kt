package app.shizhang.pocketledger

internal const val CLEAR_HOLD_MS = 480L
internal val entryKeys =
    listOf("1", "2", "3", "删除", "4", "5", "6", "+", "7", "8", "9", "−", ".", "0", "00", "完成")

// Work in the original currency's minor units until the bill is priced.
internal data class EntryAmount(
    val digits: String = "",
    val accumulator: Long = 0,
    val op: String = "",
    val resolved: Boolean = false,
) {
    val result: Long
        get() {
            val value = parseCents(digits) ?: 0L
            return when (op) {
                "+" -> accumulator + value
                "−" -> accumulator - value
                else -> value
            }
        }

    val action
        get() = if (op.isEmpty()) "完成" else "="

    val display: String
        get() {
            val value = if ('.' in digits) digits else digits.ifEmpty { "0" } + ".00"
            return if (op.isEmpty()) value
            else decimal(accumulator) + " $op " + if (digits.isEmpty()) "" else value
        }

    fun press(key: String): EntryAmount =
        when (key) {
            "清空" -> EntryAmount()
            "删除" ->
                if (digits.isEmpty() && op.isNotEmpty()) EntryAmount(decimal(accumulator))
                else copy(digits = digits.dropLast(1), resolved = false)
            "+",
            "−",
            "=" -> {
                val value = result
                require(value >= 0) { "金额不能为负数，请调整算式" }
                require(value <= MAX_MONEY) { "计算结果超出金额上限" }
                when {
                    key != "=" -> EntryAmount(accumulator = value, op = key)
                    op.isEmpty() -> this
                    else -> EntryAmount(decimal(value), resolved = true)
                }
            }
            else -> {
                val prior = if (resolved) "" else digits
                val next =
                    when {
                        key == "." -> if ('.' in prior) prior else prior.ifEmpty { "0" } + "."
                        prior == "0" -> key
                        else -> prior + key
                    }.let { if (it == "00") "0" else it }
                if (parseCents(next) == null) this else copy(digits = next, resolved = false)
            }
        }
}

internal data class KindDraft(val row: Bill, val fee: Long, val coupon: Long, val picked: Boolean)
