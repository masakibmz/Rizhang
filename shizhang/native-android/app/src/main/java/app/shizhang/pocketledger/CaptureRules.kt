package app.shizhang.pocketledger

import java.math.RoundingMode
import java.net.URL
import java.time.LocalDate
import java.time.LocalDateTime
import java.time.LocalTime
import javax.net.ssl.HttpsURLConnection
import org.json.JSONObject

// Only the two currency codes go to the rate service. No account or amount is sent.
fun fetchRate(code: String): Rate? =
    runCatching {
            require(Regex("[A-Z]{3}").matches(code) && code != BASE)
            val conn =
                URL("https://api.frankfurter.dev/v2/rate/$code/CNY").openConnection()
                    as HttpsURLConnection
            try {
                conn.connectTimeout = 8000
                conn.readTimeout = 8000
                conn.useCaches = false
                conn.instanceFollowRedirects = false
                require(conn.responseCode == 200)
                val body = conn.inputStream.bounded(8192).toString(Charsets.UTF_8)
                val reply = JSONObject(body)
                require(reply.str("base") == code && reply.str("quote") == BASE)
                val text = Regex(""""rate"\s*:\s*([0-9.eE+-]+)""").find(body)!!.groupValues[1]
                val number = text.toBigDecimal()
                require(number.scale() in -12..32)
                Rate.parse(
                    number.setScale(8, RoundingMode.HALF_UP).stripTrailingZeros().toPlainString(),
                    reply.str("date"),
                )
            } finally {
                conn.disconnect()
            }
        }
        .getOrNull()

private fun normalize(text: String) =
    text
        .map { ch ->
            when (ch) {
                in '０'..'９' -> '0' + (ch - '０')
                '．' -> '.'
                '，' -> ','
                '：' -> ':'
                '￥' -> '¥'
                '−',
                '－' -> '-'
                '＋' -> '+'
                else -> ch
            }
        }
        .joinToString("")
        .trim()

private fun String.hasAny(vararg words: String) = words.any { contains(it) }

private const val digits = "零一二三四五六七八九"
private const val chinese = "[0-9零〇一二两三四五六七八九]"
private const val numeric = "[0-9零〇一二两三四五六七八九十百千万亿]+"

private fun digit(c: Char) =
    when (c) {
        in '0'..'9' -> c - '0'
        '两' -> 2
        '〇' -> 0
        else -> digits.indexOf(c)
    }

private fun chineseInt(s: String): Long? {
    if (s.isBlank() || s.length > 20) return null
    var total = 0L
    var part = 0L
    var n = 0L
    var previous = 10000L
    var large = 1000000000L
    var has = false
    for (ch in s) {
        val value = digit(ch)
        if (value >= 0) {
            n = n * 10 + value
            if (n > 9999999999L) return null
            has = true
            continue
        }
        val unit =
            when (ch) {
                '十' -> 10L
                '百' -> 100L
                '千' -> 1000L
                '万' -> 10000L
                '亿' -> 100000000L
                else -> return null
            }
        if (unit < 10000) {
            if (unit >= previous || n > 9 || !has && unit != 10L) return null
            part += (if (has) n else 1L) * unit
            previous = unit
        } else {
            if (unit >= large || part + n <= 0L || part + n > 9999999999L / unit) return null
            total += (part + n) * unit
            part = 0
            previous = 10000
            large = unit
        }
        n = 0
        has = false
    }
    return (total + part + n).takeIf { it <= 9999999999L }
}

fun voiceAmount(expression: String): Long? {
    val v =
        expression
            .replace("块钱", "块")
            .replace("毛", "角")
            .replace('点', '.')
            .removeSuffix("元")
            .removeSuffix("块")
            .replace('元', '.')
            .replace('块', '.')
    val minorOnly = '.' !in v && v.hasAny("角", "分")
    val whole = if (minorOnly) 0L else chineseInt(v.substringBefore('.')) ?: return null
    val tail = if (minorOnly) v else v.substringAfter('.', "")
    val fen =
        when {
            tail.isEmpty() -> 0
            tail.contains("角") -> {
                val match = Regex("($chinese)角($chinese)?分?").matchEntire(tail) ?: return null
                digit(match.groupValues[1][0]) * 10 +
                    (match.groupValues[2].firstOrNull()?.let(::digit) ?: 0)
            }
            else -> {
                val n = tail.removeSuffix("分")
                if (n.length !in 1..2 || n.any { digit(it) < 0 }) return null
                if (n.length == 2) digit(n[0]) * 10 + digit(n[1])
                else digit(n[0]) * if (tail.endsWith("分")) 1 else 10
            }
        }
    return (whole * 100 + fen).takeIf { it in 1..MAX_MONEY }
}

private fun transactionDate(s: String, ref: LocalDateTime): String {
    var date =
        when {
            s.hasAny("前晚", "前天") -> ref.toLocalDate().minusDays(2)
            s.hasAny("昨天", "昨晚", "昨日", "昨早") -> ref.toLocalDate().minusDays(1)
            else -> ref.toLocalDate()
        }
    Regex("""(?<!\d)([12]\d{3})[-/.年](\d{1,2})[-/.月](\d{1,2})(?!\d)""")
        .find(s)
        ?.destructured
        ?.let { (y, m, d) ->
            date = runCatching { LocalDate.of(y.toInt(), m.toInt(), d.toInt()) }.getOrDefault(date)
        }
    var time =
        when {
            s.hasAny("昨晚", "前晚", "晚上", "今晚", "晚餐", "晚饭") -> LocalTime.of(19, 0)
            s.hasAny("早上", "早餐", "早饭", "今早") -> LocalTime.of(8, 0)
            s.hasAny("中午", "午餐", "午饭") -> LocalTime.NOON
            "下午" in s -> LocalTime.of(15, 0)
            else -> ref.toLocalTime()
        }
    Regex("""(?<!\d)([0-2]?\d):([0-5]\d)(?::([0-5]\d))?""").find(s)?.destructured?.let { (h, m, sec)
        ->
        time =
            runCatching { LocalTime.of(h.toInt(), m.toInt(), sec.toIntOrNull() ?: 0) }
                .getOrDefault(time)
    }
    Regex("($numeric)点(半|${numeric}分)?").find(s)?.destructured?.let { (hour, minute) ->
        var h = chineseInt(hour)?.toInt() ?: return@let
        if (h < 12 && s.hasAny("昨晚", "前晚", "下午", "晚上", "今晚")) h += 12
        val m = if (minute == "半") 30 else chineseInt(minute.removeSuffix("分"))?.toInt() ?: 0
        if (h in 0..23 && m in 0..59) time = LocalTime.of(h, m)
    }
    return date.atTime(time).format(timestamp)
}

private fun suggestedDraft(
    b: Book,
    lib: JSONObject,
    kind: String,
    cents: Long,
    date: String,
    note: String,
    method: String,
): Bill {
    val type = if (kind == "收入") "收入" else "支出"
    val groups =
        (b.rows.filter { it.kind == type }.map { it.category }.filter { it.isNotBlank() } +
                lib.strings(type) +
                b.raw.dict("extraCats").strings(type))
            .distinct()
    var best = 0
    var top = if (type == "收入") "收款" else "其他"
    var child = ""
    fun score(key: String, parent: String): Int {
        val direct =
            listOf(key, b.categoryName(type, parent, key))
                .filter { it.length >= 2 && note.contains(it, true) }
                .maxOfOrNull { it.length } ?: 0
        if (direct > 0) return 10 + direct
        return lib.dict("keywords")
            .str(key)
            .split(' ')
            .filter { it.length >= 2 && note.contains(it, true) }
            .maxOfOrNull { it.length } ?: 0
    }
    for (group in groups) {
        if (b.raw.dict("categoryPrefs").dict(type).dict(group).flag("removed")) continue
        val main = score(group, "") * 2
        if (main > best) {
            top = group
            best = main
            child = ""
        }
        val keys =
            lib.dict("subs").strings(group) +
                b.raw.dict("extraItems").strings("$type/$group") +
                b.rows
                    .asSequence()
                    .filter { it.kind == type && it.category == group }
                    .map { it.sub }
                    .distinct()
                    .toList()
        for (sub in keys.distinct()) {
            if (
                sub.isBlank() ||
                    b.raw.dict("categoryPrefs").dict("$type/$group").dict(sub).flag("removed")
            )
                continue
            val subScore = score(sub, group)
            if (subScore > 0 && subScore * 2 + 1 > best) {
                best = subScore * 2 + 1
                top = group
                child = sub
            }
        }
    }
    if (type == "支出" && best == 0)
        top =
            when {
                note.hasAny("吃", "饭", "面馆", "烧烤", "火锅") -> "餐饮"
                note.hasAny("滴滴", "车票") -> "交通"
                note.hasAny("买", "商店") -> "购物"
                else -> "其他"
            }
    val account =
        b.accounts
            .map { key ->
                val names =
                    listOf(
                        key,
                        b.accountName(key),
                        b.wallet.dict(key).str("issuer"),
                        if (key == "微信支付") "微信" else "",
                    )
                key to
                    (names
                        .filter { it.length >= 2 && method.contains(it) }
                        .maxOfOrNull { it.length } ?: 0)
            }
            .maxByOrNull { it.second }
            ?.takeIf { it.second > 0 }
            ?.first ?: b.suggested(type, top, child)
    return Bill(
        amount = cents,
        type = kind,
        date = date,
        note = note.trim().take(160),
        category = top,
        sub = child,
        from = account,
    )
}

fun voiceDraft(
    phrase: String,
    b: Book,
    lib: JSONObject,
    ref: LocalDateTime = LocalDateTime.now(),
): Bill? {
    val s = normalize(phrase).replace(" ", "")
    if (s.length !in 1..512 || s.hasAny("美元", "美金", "港币", "日元", "英镑", "欧元", "失败", "没花钱"))
        return null
    val num = "$numeric(?:[.点]${chinese}{1,2})?"
    val pattern =
        "(?<![0-9.点])$num(?:元|块钱?)(?:${chinese}[角毛]${chinese}分?|${chinese}[毛角]|${chinese}{1,2}分?)?(?![0-9.])"
    val total = Regex("(?:合计|总共|一共|实付)($pattern)").find(s)?.groupValues?.get(1)
    val values = Regex(pattern).findAll(s).map { it.value }.toList()
    if (total == null && values.size > 1) return null
    val match =
        total
            ?: values.firstOrNull()
            ?: Regex("(?:花了?|消费了?|支付了?|付了?|收入|支出|收到|到账|退款|¥)($num)(?![0-9.点年月日号个])")
                .find(s)
                ?.groupValues
                ?.get(1)
            ?: Regex("${chinese}[毛角]${chinese}?分?").find(s)?.value
            ?: if (!s.hasAny("尾号", "订单", "卡号", "电话", "时间"))
                Regex("$num[。!！]?$").find(s)?.value?.trimEnd('。', '!', '！')
            else null
    val cents = voiceAmount(match ?: return null) ?: return null
    val kind =
        when {
            s.hasAny("退回", "退款", "退了", "退钱") -> "退款"
            s.hasAny("收入", "收款", "收到", "到账", "工资", "赚了", "奖金", "入账") -> "收入"
            else -> "支出"
        }
    val without = s.replace(match, "")
    val note =
        without
            .replace(Regex("昨晚|前天|昨天|今天|使用|用了|用?(?:微信支付|微信|支付宝|现金)|花了|消费了|支付了|付款|通过|[，,。]"), "")
            .ifBlank { s }
    return suggestedDraft(b, lib, kind, cents, transactionDate(without, ref), note, s)
}

fun ocrDraft(
    raw: String,
    b: Book,
    lib: JSONObject,
    ref: LocalDateTime = LocalDateTime.now(),
): Bill? {
    // OCR sometimes removes the space between the calendar date and clock.
    val text =
        normalize(raw)
            .replace(Regex("""([12]\d{3}[-/.年]\d{1,2}[-/.月]\d{1,2}日?)(?=\d{2}:\d{2})"""), "$1 ")
    if (text.length !in 1..20000 || text.hasAny("交易失败", "支付失败", "已取消支付", "交易关闭", "等待付款", "待付款"))
        return null
    val lines = text.lines().map { it.trim() }.filter { it.length in 1..320 }.take(300)
    fun field(vararg labels: String): String {
        for (key in labels) for ((i, line) in lines.withIndex()) if (line.startsWith(key)) {
            if (key == "付款方" && line.startsWith("付款方式")) continue
            val candidate =
                line.removePrefix(key).trimStart(' ', ':').ifEmpty {
                    lines.getOrNull(i + 1).orEmpty()
                }
            if (candidate.length in 1..96) return candidate
        }
        return ""
    }
    val candidates = mutableListOf<Triple<Int, Long, Int>>()
    val digits =
        """([0-9]{1,3}(?:,[0-9]{3})+(?:\.[0-9]{1,2})?|[0-9]{1,10}(?:\.[0-9]{1,2})?)(?![0-9.,])"""
    val label = "(退款金额|退回金额|实付金额|实际支付|实付款|实付|到账金额|入账金额|支付金额|收款金额|收入金额|交易金额|消费金额|合计|总计|金额)"
    for ((i, line) in lines.withIndex()) {
        val prev = lines.getOrNull(i - 1).orEmpty().replace(" ", "")
        val s = (if (Regex("$label:?¥?").matches(prev)) prev else "") + line.replace(" ", "")
        if (
            s.hasAny(
                "余额",
                "优惠",
                "折扣",
                "原价",
                "单号",
                "手续费",
                "积分",
                "尾号",
                "订单编号",
                "编号",
                "日元",
                "美元",
                "港币",
                "USD",
                "JPY",
                "HKD",
                "$",
                "€",
            ) && !s.hasAny("实付", "到账金额", "退款金额")
        )
            continue
        if (Regex("(?:账户余额|余额|手续费|优惠券?|原价|单号|卡号|尾号):?").matches(prev)) continue
        if (s.hasAny("$", "美元", "港币", "€", "日元", "USD", "HKD", "JPY")) continue
        val labeled = Regex("$label:?[+-]?¥?[+-]?$digits").find(s)
        val (score, number) =
            if (labeled != null) {
                val heading = labeled.groupValues[1]
                val score =
                    when {
                        heading.hasAny("退款", "退回") -> 120
                        heading.hasAny("实付", "实际", "到账", "入账") -> 110
                        heading == "金额" -> 74
                        else -> 96
                    }
                score to labeled.groupValues[2]
            } else {
                val value = Regex("(?:[+-]?¥[+-]?|^[+-])$digits").find(s)?.groupValues?.get(1)
                when {
                    value != null -> (if (s.hasAny("+", "-")) 92 else 80) to value
                    Regex("${digits}元").matches(s) -> 78 to s.dropLast(1)
                    Regex("""\d{1,9}\.\d{2}""").matches(s) -> 45 to s
                    else -> continue
                }
            }
        val cents = parseCents(number.replace(",", "")) ?: continue
        if (cents > 0) candidates.add(Triple(score, cents, i))
    }
    val best = candidates.maxByOrNull { it.first } ?: return null
    if (candidates.any { it.first == best.first && it.second != best.second }) return null
    val kind =
        when {
            text.hasAny("退款成功", "已退款", "退款到账", "退款金额", "退回金额", "商户退款") -> "退款"
            text.hasAny("收款成功", "收入金额", "已到账", "到账金额", "转账收入", "入账金额", "收款金额") ||
                lines[best.third].contains("+") -> "收入"
            else -> "支出"
        }
    val merchant =
        field("商户全称", "商户名称", "收款商户", "商家名称", "消费商户", "收款方", "付款方", "商品说明", "交易对方", "商户:", "备注")
            .ifEmpty {
                lines
                    .getOrNull(best.third - 1)
                    ?.takeUnless {
                        it.hasAny("支付", "金额", "交易", "余额", "订单", "¥", ":", "成功") || it.length > 50
                    }
                    .orEmpty()
            }
    val method = field("支付方式", "付款方式", "扣款账户", "收款账户", "入账账户", "交易账户").ifBlank { text }
    val labeledDate = field("交易时间", "支付时间", "付款时间", "交易日期", "到账时间", "退款时间")
    val date =
        labeledDate.takeIf { it.contains(':') }
            ?: run {
                Regex("""[12]\d{3}[-/.年]\d{1,2}[-/.月]\d{1,2}日?(?:\s*\d{1,2}:\d{2}(?::\d{2})?)?""")
                    .find(text)
                    ?.value ?: labeledDate
            }
    return suggestedDraft(b, lib, kind, best.second, transactionDate(date, ref), merchant, method)
}
