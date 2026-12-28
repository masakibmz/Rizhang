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

// The editor owns the rate. Parsed amounts stay in the spoken unit until
// Bill.priced performs the single conversion when the user taps 完成.
data class CaptureUnit(val code: String = BASE, val rate: Rate? = null) {
    fun applyTo(row: Bill) = row.copy(currency = code, rate = if (code == BASE) null else rate)

    fun amountText(raw: String): String? {
        val input = normalize(raw)
        val tokens = currencyToken.findAll(input).toList()
        if (tokens.isEmpty()) return input
        val result = StringBuilder()
        var at = 0
        for (token in tokens) {
            val label = token.value.uppercase()
            val unit = when (label) {
                "¥" -> if (code == "JPY") "JPY" else BASE
                "$" -> if (code in dollarUnits) code else "USD"
                else -> currencyLabels[label] ?: label
            }
            if (unit != code) return null
            result.append(input, at, token.range.first)
            val previous = result.lastOrNull { it != ' ' && it != '\t' }
            val suffix = previous != null && (digit(previous) >= 0 || previous in "十百千万亿")
            result.append(if (suffix) "元" else "¥")
            at = token.range.last + 1
        }
        return result.append(input, at, input.length).toString()
    }
}

private val dollarUnits = setOf("USD", "HKD", "CAD", "AUD", "SGD", "TWD", "NZD")
private val currencyLabels =
    unitNames.entries.associate { it.value to it.key } +
        mapOf("美金" to "USD", "US$" to "USD", "港元" to "HKD", "HK$" to "HKD", "台币" to "TWD",
            "日币" to "JPY", "日圆" to "JPY", "韩币" to "KRW", "澳币" to "AUD", "新币" to "SGD",
            "€" to "EUR", "£" to "GBP", "₩" to "KRW", "RMB" to BASE)
private val currencyToken = Regex(
    currencyLabels.keys.sortedByDescending { it.length }.joinToString("|") { Regex.escape(it) } +
        "|[¥$]|(?<![a-z])(?:" + java.util.Currency.getAvailableCurrencies().joinToString("|") { it.currencyCode } + ")(?![a-z])",
    RegexOption.IGNORE_CASE,
)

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
    game: String? = null,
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
    if (game != null && type == "支出" &&
        !b.raw.dict("categoryPrefs").dict(type).dict("游戏").flag("removed")) {
        top = "游戏"
        child = game.takeUnless {
            it == top || b.raw.dict("categoryPrefs").dict("$type/$top").dict(it).flag("removed")
        }.orEmpty()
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

// Strip only recognized spans. Keeping the placeholders also prevents two
// independent numbers on either side of a removed name from being joined.
private val spokenDate =
    Regex(
        """(?<!\d)(?:[12]\d{3}[-/.年])?\d{1,2}月\d{1,2}[日号]?|(?<!\d)[12]\d{3}[-/.]\d{1,2}[-/.]\d{1,2}(?!\d)|(?:$numeric)月(?:$numeric)[日号]|(?:周|星期)[一二三四五六日天]"""
    )
private val dayWords = Regex("前天|昨天|今天|昨日|昨早|昨晚|前晚|今晚|今早|上午|下午|中午|早上|晚上|凌晨|傍晚|午夜|早晨|清晨")
private val spokenClock =
    Regex("($numeric)(?::([0-9]{1,2})(?::([0-9]{2}))?(?![0-9])|点(半|$numeric)?(分|钟)?)")
private val clockHint =
    Regex("(?:时间|时刻|凌晨|午夜|早上|上午|中午|下午|傍晚|晚上|早晨|清晨|昨天|今天|昨日|前天|昨早|昨晚|前晚|今晚|今早|[日号])(?:是|在)?[:,]?$")
private val voiceNumber =
    Regex(
        """$numeric(?:[点.:]$numeric)*(?:(?:元钱?|块钱?)(?:$chinese[毛角]$chinese?分?|$chinese{1,2}分?)?|[角毛]$chinese?分?|分)?"""
    )
private val quantity =
    Regex("^(?:[年月日号时个杯瓶份人盒件包张次笔天辆斤套碗双台本岁折公里克位页层钟秒米]|分钟|小时|周|晚|共|点|单|串|支|袋|箱|只|顿|根|桌|家|趟|盘|罐)")
private val identifiers =
    Regex("(?:银行卡尾号|尾号|后四位|卡号|订单号?|单号|编号|电话|手机号?|流水号|验证码|取件码)(?:为|是)?[:#]?[0-9零〇一二两三四五六七八九十百千万亿-]+")
private val shorthandClock = Regex("(?:时间|日期|时刻)(?:为|是)?[:#]?$")
private val moneyLead =
    Regex(
        "(?:(实付(?:款|金额)?|实际支付|合计|总共|总计|原价|优惠|改成|改为|不对|说错了|花费|花|消费|支付|付款|付|用了|支出|收入|收款|收到|到账|入账|赚|退款|退回|金额|刷)(?:了|是|为)?[:,]?(?:人民币|¥)?|人民币|¥)$"
    )
private val priceBoundary = Regex("^(?:$|[,。!！、；;？?]|买|付|用|花|支付|消费|实付|原价|优惠|总共|总计|合计|改成|改为|不对|说错了|还是|或者|和|又|加)")

private data class SpokenPrice(val range: IntRange, val cents: Long, val explicit: Boolean)

private fun voicePrices(s: String): List<SpokenPrice>? {
    val results = mutableListOf<SpokenPrice>()
    for (hit in voiceNumber.findAll(s)) {
        val before = s.take(hit.range.first)
        val after = s.drop(hit.range.last + 1)
        val value = hit.value
        val lead = moneyLead.find(before.trimEnd())
        val cue = lead?.groupValues?.get(1).orEmpty()
        val unit = value.hasAny("元", "块", "角", "毛", "分")
        if (
            shorthandClock.containsMatchIn(before) ||
                !unit && quantity.containsMatchIn(after) ||
                value.endsWith("分") && after.startsWith("钟")
        )
            continue
        if (
            before.endsWith('.') ||
                after.startsWith('.') && after.length > 1 ||
                value.count { it in "点.:" } > 1
        )
            return null
        // A numeral within a product name is not, by itself, a transaction.
        if (
            lead == null &&
                !unit &&
                !value.hasAny(".", "点", ":") &&
                !priceBoundary.containsMatchIn(after.trimStart()) &&
                value.length == 1 && !value[0].isDigit()
        )
            continue
        val cents =
            voiceAmount(value.replace(':', '.').replace("元钱", "元")) ?: return null
        results.add(
            SpokenPrice(
                (lead?.range?.first ?: hit.range.first)..hit.range.last,
                cents,
                cue.startsWith("实付") || cue == "改成",
            )
        )
    }
    return results
}

private data class VoicePayment(val span: IntRange, val key: String)

private fun voicePayment(text: String, b: Book, lib: JSONObject): VoicePayment? {
    val aliases =
        linkedMapOf(
            "微信支付" to "微信支付",
            "微信" to "微信支付",
            "支付宝" to "支付宝",
            "现金" to "现金",
            "花呗" to "花呗",
            "云闪付" to "云闪付",
            "零钱通" to "微信支付",
            "零钱" to "微信支付",
            "余额宝" to "支付宝",
            "招行" to "招商银行",
            "建行" to "建设银行",
            "工行" to "工商银行",
            "农行" to "农业银行",
            "中行" to "中国银行",
            "交行" to "交通银行",
        )
    for (bank in lib.strings("bankNames")) {
        aliases[bank] = bank
        if (bank.endsWith("银行")) {
            val short = bank.removeSuffix("银行")
            if (
                short.length >= 2 &&
                    Regex(Regex.escape(short) + "(?:(?:储[蓄存]|借记|信用|贷记)?卡)").containsMatchIn(text)
            )
                aliases[short] = bank
        }
    }
    for (key in b.accounts) {
        for (alias in listOf(key, b.accountName(key), b.wallet.dict(key).str("issuer"))) {
            if (alias.length >= 2) aliases.putIfAbsent(alias, alias)
        }
    }
    val name = aliases.keys.filter { text.contains(it) }.maxByOrNull { it.length } ?: return null
    val bank = aliases.getValue(name)
    val start = text.indexOf(name)
    val suffix =
        Regex("^(?:储蓄卡|储存卡|借记卡|信用卡|贷记卡|卡)").find(text.drop(start + name.length))?.value.orEmpty()
    val type =
        when (suffix) {
            "信用卡",
            "贷记卡" -> 2
            "",
            "卡" -> null
            else -> 1
        }
    val existing =
        b.accounts
            .filter { key ->
                val labels = listOf(key, b.accountName(key), b.wallet.dict(key).str("issuer"))
                (type == null || b.accountType(key) == type) &&
                    labels.any {
                        it == name || it == bank || it.startsWith(bank) || it.startsWith(name)
                    }
            }
            .maxByOrNull { key ->
                if (key == name || b.accountName(key) == name || key == bank) 2 else 1
            }
    val canonical = if (type == 2) bank + "信用卡" else bank
    val method = existing ?: canonical.takeUnless { b.unavailable(it) || b.unavailable(name) }.orEmpty()
    val prefix = Regex("(?:使用|用了|通过|转入|转到|用|从|刷)$").find(text.take(start))
    return VoicePayment(
        (prefix?.range?.first ?: start) until start + name.length + suffix.length,
        method,
    )
}

// Keep digits and money words inside a game title out of the price scanner.
// Both platforms receive the same longest-first expression and aliases.
private class VoiceGames(private val rules: JSONObject) {
    private val words = mutableListOf<String>()
    var title: String? = null
        private set

    fun mask(text: String): String {
        val pattern = rules.str("pattern")
        if (pattern.isEmpty() || '\uFFFC' in text) return text
        return Regex(pattern).replace(text) {
            words.add(it.value)
            "\uFFFC"
        }
    }

    fun restore(item: String): String {
        if (words.isEmpty()) return item
        val context = rules.strings("cues").any { it in item } || item.endsWith("充") || item.endsWith("冲")
        val guarded = rules.strings("guarded")
        val standalone = rules.strings("standalone")
        val corrections = rules.strings("corrections")
        var i = 0
        return Regex("\uFFFC").replace(item) {
            val word = words[i++]
            val key = word.lowercase()
            val game = rules.dict("titles").str(key)
            val needsHint = key in guarded || (key in standalone && item != "\uFFFC")
            if (game.isEmpty() || (needsHint && !context)) return@replace word
            title = if (title == null || title == game) game else "游戏"
            if (key in corrections) game else word
        }
    }
}

fun voiceDraft(
    phrase: String,
    b: Book,
    lib: JSONObject,
    ref: LocalDateTime = LocalDateTime.now(),
    unit: CaptureUnit = CaptureUnit(),
): Bill? {
    if (phrase.length !in 1..512) return null
    val marker = Regex("""备\s*注[\s:：,，。]*(?:写成|改成|一下|写|是|为)?[\s:：,，。]*""").find(phrase)
    val explicit = marker?.let { phrase.drop(it.range.last + 1).trim() }?.takeIf { it.isNotEmpty() }
    val s =
        (unit.amountText(phrase.take(marker?.range?.first ?: phrase.length)) ?: return null)
            .replace(Regex("""(?<=$chinese)\s+(?=$chinese)"""), ",")
            .replace(Regex("""\s+"""), "")
            .replace("一共", "总共")
    if (
        s.isBlank() || Regex("(?:实付|改成|不对|改为|说错了)[,。!！?？:]*$").containsMatchIn(s) ||
            s.hasAny(
                "美元",
                "美金",
                "港币",
                "日元",
                "英镑",
                "欧元",
                "失败",
                "没花钱",
                "已取消",
                "未支付",
                "$",
                "€",
                "£",
            ) ||
            Regex("USD|EUR|GBP|JPY|HKD", RegexOption.IGNORE_CASE).containsMatchIn(s)
    )
        return null
    val payment = voicePayment(s, b, lib)
    var text = if (payment != null) s.replaceRange(payment.span, " ") else s
    text = text.replace(identifiers, " ").replace(Regex("(?:请)?(?:帮我)?记一笔"), " ")
    val dates = spokenDate.findAll(text).joinToString(" ") { it.value }
    text = spokenDate.replace(text, " ")
    val games = VoiceGames(lib.dict("voiceGames"))
    text = games.mask(text)
    val hasOtherNumber = voiceNumber.findAll(text).take(2).count() > 1
    var clock: LocalTime? = null
    text =
        spokenClock.replace(text) { match ->
            val (hour, colonMinute, second, pointMinute, suffix) = match.destructured
            val prefix = text.take(match.range.first).trimEnd()
            val isColon = colonMinute.isNotEmpty()
            val after = text.drop(match.range.last + 1)
            val hinted = moneyLead.containsMatchIn(prefix)
            val explicitClock =
                clockHint.containsMatchIn(prefix) ||
                    (isColon && hasOtherNumber && after.startsWith("买"))
            val timeOnly = !isColon && (pointMinute.isEmpty() || pointMinute == "半")
            if (
                !timeOnly &&
                    second.isEmpty() &&
                    (hinted ||
                        after.startsWith("元") ||
                        after.startsWith("块") ||
                        !explicitClock && suffix.isEmpty())
            )
                return@replace match.value
            val h = chineseInt(hour) ?: return@replace match.value
            val m =
                when {
                    isColon -> colonMinute.toLong()
                    pointMinute == "半" -> 30L
                    pointMinute.isBlank() -> 0L
                    else -> chineseInt(pointMinute) ?: return@replace match.value
                }
            if (h in 0..23 && m in 0..59 && (second.toIntOrNull() ?: 0) in 0..59) {
                val pm = prefix.hasAny("下午", "晚上", "昨晚", "前晚", "今晚", "傍晚")
                val localHour =
                    when {
                        h < 12 && pm -> h + 12
                        h == 12L && prefix.hasAny("凌晨", "午夜") -> 0L
                        else -> h
                    }
                clock = LocalTime.of(localHour.toInt(), m.toInt(), second.toIntOrNull() ?: 0)
            }
            " "
        }
    val prices = voicePrices(text) ?: return null
    // Select a single price, or one unambiguous 实付/改成 target. A total
    // or a second correction is never enough to guess which entry to create.
    val selected = prices.singleOrNull() ?: prices.singleOrNull { it.explicit } ?: return null
    for (price in prices.asReversed()) text = text.replaceRange(price.range, " ")
    val kind =
        when {
            s.hasAny("退回", "退款", "退了", "退钱") -> "退款"
            s.hasAny("收入", "收款", "收到", "到账", "工资", "赚了", "奖金", "入账") -> "收入"
            else -> "支出"
        }
    val date = transactionDate("$dates $text", ref)
    val timestampText =
        if (clock == null) date
        else
            date.take(10) +
                " " +
                clock!!.format(java.time.format.DateTimeFormatter.ofPattern("HH:mm:ss"))
    val item =
        text
            .replace(dayWords, "")
            .replace(Regex("不对|说错了"), "")
            .replace(Regex("[，,。！？!?、;；:¥ ]"), "")
            .replace(Regex("^(?:我刚才|我用|买了?的?|购买了?|使用|通过|付款|付了|支付了?|花了|消费了|用了?|刷了?|收入|支出|记一笔)+"), "")
            .replace(Regex("(?:付款|支付了?|付了|花了|消费了|转入|用了|使用|通过|用)$"), "")
    val restored = games.restore(item)
    val draft =
        suggestedDraft(
            b,
            lib,
            kind,
            selected.cents,
            timestampText,
            item,
            s,
            games.title,
        )
    return unit.applyTo(draft.copy(note = (explicit ?: restored).take(160), from = payment?.key ?: draft.from))
}

fun ocrDraft(
    raw: String,
    b: Book,
    lib: JSONObject,
    ref: LocalDateTime = LocalDateTime.now(),
    unit: CaptureUnit = CaptureUnit(),
): Bill? {
    if (raw.length !in 1..20000) return null
    // OCR sometimes removes the space between the calendar date and clock.
    val text =
        (unit.amountText(raw) ?: return null)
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
    return unit.applyTo(suggestedDraft(b, lib, kind, best.second, transactionDate(date, ref), merchant, method))
}
