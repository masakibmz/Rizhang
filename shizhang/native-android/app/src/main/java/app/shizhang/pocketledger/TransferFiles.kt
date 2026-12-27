package app.shizhang.pocketledger

import android.util.Xml
import java.io.ByteArrayInputStream
import java.time.LocalDate
import java.time.LocalDateTime
import java.time.format.DateTimeFormatter
import java.util.Locale
import java.util.zip.ZipInputStream
import org.json.JSONObject
import org.xmlpull.v1.XmlPullParser

data class ImportReview(
    val snapshot: Book,
    val title: String,
    val summary: String,
    val changes: JSONObject? = null,
    val backup: Backup? = null,
    val issues: List<String> = emptyList(),
    val rows: List<Bill> = emptyList(),
    val conflicts: List<Bill> = emptyList(),
    val amount: Int = 0,
    val skipped: Int = 0,
    val fileName: String = "",
    val identical: Int = 0,
    val matchedReturns: Map<String, Bill> = emptyMap(),
)

val csvHeaders = "时间,分类,二级分类,类型,金额,账户1,账户2,备注,账单标记,手续费,优惠券,标签,账单图片".split(",")

fun csvRows(text: String): List<List<String>> {
    val lines = mutableListOf<List<String>>()
    val current = mutableListOf<String>()
    val value = StringBuilder()
    var quoted = false
    var index = 0
    while (index < text.length) {
        val c = text[index++]
        when {
            c == '"' && quoted && text.getOrNull(index) == '"' -> {
                value.append('"')
                index++
            }
            c == '"' -> quoted = !quoted
            !quoted && (c == ',' || c == '\r' || c == '\n') -> {
                current += value.toString()
                value.clear()
                if (c != ',') {
                    if (current.any { it.isNotBlank() }) lines += current.toList()
                    current.clear()
                    if (c == '\r' && text.getOrNull(index) == '\n') index++
                }
            }
            else -> value.append(c)
        }
        require(current.size < 512 && lines.size <= 60_000 && value.length < 1_000_000) { "表格过大" }
    }
    require(!quoted) { "表格的引号没有闭合" }
    if (value.isNotEmpty() || current.isNotEmpty()) {
        current += value.toString()
        lines += current
    }
    return lines
}

private fun quoteCell(s: String) =
    if (s.any { it in ",\n\r\"" }) "\"" + s.replace("\"", "\"\"") + "\"" else s

private fun Bill.cells() =
    listOf(
        date.take(16),
        category,
        sub,
        type,
        decimal(amount + coupon),
        from,
        to,
        note,
        flag,
        if (fee == 0L) "" else decimal(fee),
        if (coupon == 0L) "" else decimal(coupon),
        tags,
        data.str("image"),
    )

fun exportCsv(list: List<Bill>): ByteArray =
    buildString {
            append('\uFEFF')
            append(csvHeaders.joinToString(","))
            append("\r\n")
            for (row in list) if (row.type != "退款") {
                append(row.cells().joinToString(",", transform = ::quoteCell))
                append("\r\n")
            }
        }
        .toByteArray()

private fun xlsxPart(archive: ByteArray, entryName: String): ByteArray? {
    ZipInputStream(ByteArrayInputStream(archive)).use { zip ->
        var count = 0
        while (true) {
            val entry = zip.nextEntry ?: break
            require(++count <= 2048) { "表格包含过多文件" }
            if (entry.name == entryName) return zip.bounded(48_000_000)
            zip.closeEntry()
        }
    }
    return null
}

fun xlsxRows(bytes: ByteArray): List<List<String>> {
    val rows = mutableListOf<List<String>>()
    val strings = mutableListOf<String>()
    fun read(xml: ByteArray, shared: Boolean) {
        val p = Xml.newPullParser()
        p.setFeature(XmlPullParser.FEATURE_PROCESS_DOCDECL, false)
        p.setInput(ByteArrayInputStream(xml), "UTF-8")
        var type: String? = null
        var column = 0
        val value = StringBuilder()
        var row = mutableListOf<String>()
        while (p.eventType != XmlPullParser.END_DOCUMENT) {
            if (p.eventType == XmlPullParser.START_TAG)
                when (p.name) {
                    "row" -> {
                        row = mutableListOf()
                        column = 0
                    }
                    "si",
                    "c" -> {
                        value.clear()
                        type = p.getAttributeValue(null, "t")
                        val ref =
                            p.getAttributeValue(null, "r").orEmpty().takeWhile { it in 'A'..'Z' }
                        if (ref.isNotEmpty()) {
                            require(ref.length <= 3)
                            column = ref.fold(0) { a, c -> a * 26 + (c - 'A' + 1) } - 1
                        }
                    }
                    "t",
                    "v" -> value.append(p.nextText())
                }
            if (p.eventType == XmlPullParser.END_TAG)
                when (p.name) {
                    "si" -> if (shared) strings += value.toString()
                    "c" ->
                        if (!shared) {
                            require(column in row.size..511) { "表格列无效" }
                            while (row.size < column) row.add("")
                            row.add(
                                if (type == "s") strings[value.toString().toInt()]
                                else value.toString()
                            )
                            column++
                        }
                    "row" ->
                        if (!shared && row.isNotEmpty()) {
                            rows += row
                            require(rows.size <= 60001)
                        }
                }
            p.next()
        }
    }
    xlsxPart(bytes, "xl/sharedStrings.xml")?.let { read(it, true) }
    read(requireNotNull(xlsxPart(bytes, "xl/worksheets/sheet1.xml")) { "找不到第一张工作表" }, false)
    return rows
}

private fun importDate(text: String): String {
    val v = text.trim().replace('/', '-').replace('T', ' ')
    val format =
        DateTimeFormatter.ofPattern("uuuu-M-d H:mm[:ss]", Locale.ROOT)
            .withResolverStyle(java.time.format.ResolverStyle.STRICT)
    val dt =
        if (" " in v) LocalDateTime.parse(v, format)
        else LocalDate.parse(v, DateTimeFormatter.ofPattern("uuuu-M-d")).atStartOfDay()
    return timestamp.format(dt)
}

private fun amountCell(value: String, optional: Boolean = false): Long {
    val text = value.trim().removePrefix("¥").removePrefix("￥").trim()
    if (text.isEmpty() && optional) return 0
    require(text.length <= 30 && text.matches(Regex("""\d+(?:\.\d+)?"""))) { "金额格式错误" }
    return text.toBigDecimal().movePointRight(2).longValueExact().also {
        require(it in 0..MAX_MONEY)
    }
}

private fun Bill.identity(original: Boolean): String {
    if (!original) return cells().joinToString("\u001f")
    return listOf(
            date,
            type,
            category,
            sub,
            from,
            to,
            note,
            tags,
            flag,
            ref,
            originalFee,
            originalCoupon,
            currency,
            this.original,
            data.str("image"),
        )
        .joinToString("\u001f")
}

fun parseTable(
    table: List<List<String>>,
    book: Book,
    file: String,
    overrides: Map<String, Rate> = emptyMap(),
): ImportReview {
    val headerAt =
        table.take(64).indexOfFirst { cols ->
            cols.map { it.trim().removePrefix("\uFEFF") }.containsAll(listOf("时间", "类型", "金额"))
        }
    require(headerAt >= 0) { "未找到时间、类型和金额表头，请选择钱迹 XLSX 或 UTF-8 CSV" }
    val head = table[headerAt].map { it.trim().removePrefix("\uFEFF") }
    require(head.filter { it.isNotEmpty() }.let { it.distinct().size == it.size }) { "表头重复" }
    val identified = "ID" in head
    // Only detect a complete numeric exponent in an external spreadsheet cell.
    // A UUID can legitimately contain a hexadecimal digit E followed by a dash.
    val scientificId = Regex("""[+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)[eE][+-]?[0-9]+""")
    val original = identified || head.any { it in listOf("账本", "币种", "记账者", "关联账单") }
    val add = mutableListOf<Bill>()
    val conflicts = mutableListOf<Bill>()
    val errors = mutableListOf<String>()
    var identical = 0
    var skipped = 0
    var bad = 0
    val inFile = mutableMapOf<String, Bill>()
    val stored = book.byId
    val copies =
        if (!identified)
            (book.rows + book.trash).groupingBy { it.identity(original) }.eachCount().toMutableMap()
        else mutableMapOf()
    val retired =
        book.trash
            .flatMap { listOf(it.id, it.data.str("localID")) }
            .filter { it.isNotBlank() }
            .toMutableSet()
    val versions = book.raw.dict("syncVersions")
    for (key in versions.keys()) if (versions.dict(key).has("deletedAt")) retired.add(key)
    fun issue(index: Int, why: String) {
        bad++
        if (errors.size < 10) errors.add("第 ${index+1} 行 · $why")
    }
    for (i in headerAt + 1 until table.size) {
        val row = table[i]
        if (row.all { it.isBlank() }) continue
        try {
            require(
                row.indices.none { row[it].isNotBlank() && head.getOrNull(it).isNullOrEmpty() }
            ) {
                "存在无表头的数据"
            }
            val values =
                head
                    .mapIndexedNotNull { c, key ->
                        if (key.isEmpty()) null else key to row.getOrNull(c).orEmpty()
                    }
                    .toMap()
            fun v(key: String) = values[key].orEmpty()
            val id = if (identified) v("ID").trim() else uuid()
            require(!identified || (id.isNotEmpty() && !scientificId.matches(id))) { "ID 无效" }
            val ref = v("关联账单").trim()
            if (id in retired || ref in retired) {
                skipped++
                continue
            }
            val type = v("类型").trim().replace("信用卡还款", "还款")
            require(type in kinds) { "类型无效" }
            val date = importDate(v("时间"))
            val fee = amountCell(v("手续费"), true)
            val coupon = amountCell(v("优惠券"), true)
            val raw = amountCell(v("金额")) - if (original) 0L else coupon
            require(raw >= 0 && raw + coupon > 0 && fee <= raw + coupon) { "请检查实付和优惠券" }
            val code =
                when (val currency = v("币种").trim().uppercase()) {
                    "",
                    "CNY",
                    "人民币",
                    "RMB",
                    "¥",
                    "￥" -> BASE
                    else -> unitNames.entries.find { it.value == currency }?.key ?: currency
                }
            require(Regex("[A-Z]{3}").matches(code)) { "币种无效" }
            val rate =
                if (code == BASE) null
                else
                    when {
                        v("汇率").isNotBlank() -> Rate.parse(v("汇率"), whenUpdated = date)
                        stored[id]?.currency == code -> stored[id]?.rate
                        else -> overrides[code] ?: book.rates.optJSONObject(code)?.let(Rate::from)
                    }
            if (code != BASE && rate == null) throw MissingRate(code)
            val flag =
                when (val f = v("账单标记").trim()) {
                    "nc" -> "不计收支"
                    "nb" -> "不计预算"
                    "nc&nb",
                    "不计收支和预算" -> "不计收支&预算"
                    else -> f
                }
            require(flag in listOf("", "不计收支", "不计预算", "不计收支&预算")) { "账单标记无效" }
            val data =
                json(
                    "source" to JSONObject(values),
                    "external" to identified,
                    "origin" to "qianji",
                    "image" to v("账单图片"),
                    "extra" to
                        JSONObject(
                            values.filterKeys { it !in csvHeaders && it != "ID" && it != "关联账单" }
                        ),
                )
            val bill =
                Bill(
                    id,
                    type,
                    date,
                    rate?.convert(raw) ?: raw,
                    v("分类"),
                    v("二级分类"),
                    v("账户1"),
                    v("账户2"),
                    v("备注"),
                    flag,
                    rate?.convert(fee) ?: fee,
                    rate?.convert(coupon) ?: coupon,
                    v("标签"),
                    ref,
                    code,
                    raw,
                    rate,
                    fee,
                    coupon,
                    data = data,
                )
            val identity = bill.identity(original)
            if (!identified && (copies[identity] ?: 0) > 0) {
                copies[identity] = copies.getValue(identity) - 1
                identical++
                continue
            }
            val seen = inFile[id]
            if (seen != null) {
                if (seen.identity(true) == bill.identity(true)) identical++
                else issue(i, "同一 ID 对应不同账单")
                continue
            }
            inFile[id] = bill
            val old = stored[id]
            when {
                old == null -> add += bill
                old.identity(true) == identity && old.amount == bill.amount -> identical++
                else -> conflicts += bill
            }
        } catch (e: MissingRate) {
            throw e
        } catch (e: Exception) {
            issue(
                i,
                e.message?.takeIf { it.length < 60 && it.any { c -> c.code > 255 } } ?: "时间或金额格式无效",
            )
        }
    }
    require(inFile.isNotEmpty() || identical + skipped + bad > 0) { "表格中没有账单" }
    for (r in inFile.values) if (r.ref.isNotEmpty()) {
        val originalRow = inFile[r.ref] ?: stored[r.ref]
        if (originalRow == null || r.type == "退款" && originalRow.type != "支出") {
            bad++
            if (errors.size < 10) errors.add("缺少关联原单，请导入完整表格")
        }
    }
    // Suggest a link only for 1:1 matches with an explicitly exported row.
    val returns =
        if (identified) {
            val sent =
                book.rows
                    .filter { r ->
                        r.rate == null &&
                            r.data.has("sent") &&
                            r.data.str("origin") == "local" &&
                            !r.data.flag("external") &&
                            !r.data.flag("edited") &&
                            r.type != "退款" &&
                            r.id !in inFile
                    }
                    .groupBy { it.identity(false) }
            val frequency = add.groupingBy { it.identity(false) }.eachCount()
            add.mapNotNull { r ->
                    val key = r.identity(false)
                    if (r.rate != null || frequency[key] != 1) null
                    else sent[key]?.singleOrNull()?.let { r.id to it }
                }
                .toMap()
        } else emptyMap()
    return ImportReview(
        book,
        "核对钱迹账单",
        "新增 ${add.size} 笔，已有 $identical 笔，有变更 ${conflicts.size} 笔，跳过已删除 $skipped 笔，异常 $bad 笔。",
        issues = errors,
        rows = add,
        conflicts = conflicts,
        amount = add.size,
        skipped = identical + skipped,
        fileName = file,
        identical = identical,
        matchedReturns = returns,
    )
}

class MissingRate(val code: String) : IllegalArgumentException("请补充 $code 汇率")

fun ImportReview.localConflict(r: Bill): Boolean {
    val old = snapshot.byId[r.id] ?: return false
    return old.data.str("origin") != "qianji" || old.data.flag("edited")
}

fun ImportReview.applyTable(
    replace: Boolean,
    updateSource: Boolean = replace,
    linkReturns: Boolean = false,
): JSONObject {
    require(issues.isEmpty())
    val updates =
        conflicts.filter { if (localConflict(it)) replace else updateSource }.associateBy { it.id }
    val links = if (linkReturns) matchedReturns else emptyMap()
    val incoming = rows.associateBy { it.id }
    val aliases = links.entries.associate { it.value.id to it.key }
    fun follow(row: JSONObject): JSONObject {
        val id = aliases[row.str("ref")] ?: return row
        return row.patched("ref" to id)
    }
    val fresh = rows.filterNot { it.id in links }
    val live =
        fresh.map { follow(it.toJson()) } +
            snapshot.rows.map { old ->
                val external = aliases[old.id]
                val revised = if (external != null) incoming[external] else updates[old.id]
                if (revised == null) follow(old.data)
                else {
                    if (old.reserve != 0L)
                        require(
                            old.from == revised.from &&
                                old.to == revised.to &&
                                old.amount == revised.amount &&
                                revised.type == "转账"
                        ) {
                            "留存转账有变更，请保留本机修改并在钱包核对"
                        }
                    val data = revised.data.patched("localID" to old.data.opt("localID"))
                    if (external != null) {
                        data
                            .put("localID", old.id)
                            .put("localTime", old.date)
                            .put("origin", "local")
                            .put("sent", old.data.opt("sent"))
                    }
                    for (k in listOf("accountUse", "savingsFlow", "localTime")) if (old.data.has(k))
                        data.put(k, old.data.get(k))
                    if (
                        revised.type == "还款" &&
                            old.type == "还款" &&
                            revised.to == old.to &&
                            (old.day == revised.day ||
                                old.data.str("statementID") ==
                                    snapshot.wallet.dict(old.to).dict("statement").str("id") &&
                                    revised.day >=
                                        snapshot.wallet.dict(old.to).dict("statement").str("since"))
                    ) {
                        data.put("statementID", old.data.opt("statementID"))
                    }
                    follow(revised.copy(photos = old.photos, data = data).toJson())
                }
            }
    val deleted =
        if (aliases.isEmpty()) snapshot.trash.map { it.data }
        else snapshot.trash.map { follow(it.data) }
    val h =
        json(
            "name" to fileName,
            "count" to fresh.size,
            "linked" to links.size,
            "date" to now(),
            "updates" to updates.size,
            "matched" to skipped,
        )
    return snapshot
        .updatedRows(live, deleted)
        .put("history", (snapshot.raw.objects("history") + h).array())
}
