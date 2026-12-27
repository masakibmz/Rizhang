package app.shizhang.pocketledger

import java.time.LocalDateTime
import org.json.JSONObject

private fun versioned(uid: String, row: JSONObject?, version: JSONObject?): JSONObject {
    val meta =
        version?.patched("changedIn" to null)
            ?: json(
                "cycle" to if (row?.has("deletedAt") == true) 1 else 0,
                "updatedAt" to 0,
                "revision" to 0,
                "event" to "",
                "deletedAt" to row?.opt("deletedAt"),
            )
    return json(
        "id" to uid,
        "version" to meta,
        "row" to
            if (meta.has("deletedAt")) null
            else row?.patched("source" to null, "receiptPhotos" to null, "trashPosition" to null),
    )
}

fun JSONObject.validateClock() {
    for (key in listOf("updatedAt", "revision", "cycle", "changedIn")) {
        if (key == "changedIn" && !has(key)) continue
        val v = opt(key)
        require(
            v is Number &&
                v.toLong() in 0..9_007_199_254_740_990L &&
                v.toDouble() == v.toLong().toDouble()
        ) {
            "同步版本无效"
        }
    }
    require(
        (long("cycle") % 2 == 1L) == has("deletedAt") &&
            opt("event") is String &&
            str("event").length <= 64
    ) {
        "删除状态无效"
    }
    if (has("deletedAt")) LocalDateTime.parse(str("deletedAt"), timestamp)
    require(!has("purged") || has("deletedAt") && long("purged") == 1L)
}

fun validateVersions(book: Book) {
    val clocks = book.raw.dict("syncVersions")
    val all = book.byId + book.trash.associateBy { it.id }
    for (uid in clocks.keys()) {
        val meta = clocks.getJSONObject(uid)
        meta.validateClock()
        val item = all[uid]
        if (item != null)
            require(!meta.has("purged") && meta.str("deletedAt") == item.data.str("deletedAt"))
        else require(meta.has("deletedAt"))
    }
    val receipts = book.raw.dict("driveReceipts")
    for (key in receipts.keys()) require(isId(key) && receipts.long(key, -1) >= 0)
    if (book.raw.has("cloudBookId"))
        require(isId(book.raw.str("cloudBookId")) || book.raw.str("cloudBookId") == "default")
}

fun syncPacket(book: Book, bookId: String, sender: String, after: Long): ByteArray {
    require(isId(sender) && after in -1..book.revision) { "请先导出全量包" }
    val clocks = book.raw.dict("syncVersions")
    val items = (book.rows + book.trash).associateBy { it.id }
    val records =
        (items.keys + clocks.keys().asSequence().toList()).mapNotNull { uid ->
            val version = clocks.optJSONObject(uid)
            if (after >= 0 && (version?.long("changedIn") ?: 0L) <= after) null
            else versioned(uid, items[uid]?.data, version)
        }
    val packet =
        json(
            "format" to "rizhang-sync-v1",
            "baseCurrency" to BASE,
            "sender" to sender,
            "bookId" to book.raw.str("cloudBookId", bookId),
            "from" to after,
            "through" to book.revision,
            "changes" to records.array(),
        )
    return packet.put("check", backupCheck(packet)).toString().toByteArray().also {
        require(it.size <= MAX_DOCUMENT)
    }
}

private fun compareRecord(incoming: JSONObject, prior: JSONObject): Int {
    val a = incoming.dict("version")
    val b = prior.dict("version")
    for (k in listOf("cycle", "purged", "updatedAt", "revision")) {
        val difference = a.long(k).compareTo(b.long(k))
        if (difference != 0) return difference
    }
    val event = a.str("event").compareTo(b.str("event"))
    return if (event != 0) event else backupCheck(incoming).compareTo(backupCheck(prior))
}

fun mergeSyncPacket(b: Book, local: String, bytes: ByteArray): ImportReview {
    val packet = JSONObject(bytes.toString(Charsets.UTF_8))
    require(
        packet.str("format") == "rizhang-sync-v1" &&
            packet.str("baseCurrency") == BASE &&
            packet.str("check") == backupCheck(packet.patched("check" to null))
    ) {
        "同步包校验失败，请选择完整的日账同步包"
    }
    val scope = packet.str("bookId")
    val sender = packet.str("sender")
    val start = packet.getLong("from")
    val end = packet.getLong("through")
    require(isId(sender) && (scope == "default" || isId(scope)) && start in -1..end && end >= 0)
    val receipts = b.raw.dict("driveReceipts")
    val cursor = receipts.long(sender, -1)
    require(start <= cursor) { "请先按顺序合并早期增量包，或重新导出全量包" }
    val pairing = scope != b.raw.str("cloudBookId", local)
    val clocks = b.raw.dict("syncVersions").patched()
    if (pairing)
        require(
            scope != "default" &&
                local != "default" &&
                start < 0 &&
                !b.raw.has("cloudBookId") &&
                b.rows.isEmpty() &&
                b.trash.isEmpty() &&
                clocks.length() == 0
        ) {
            "账本不匹配，请切换对应账本。新账本可用全量包配对。"
        }
    val existing =
        (b.rows + b.trash).associateBy { it.id }.mapValues { it.value.data }.toMutableMap()
    val seen = mutableSetOf<String>()
    var fresh = 0
    var edited = 0
    var deleted = 0
    var kept = 0
    val marks = b.raw.dict("pendingExpenses").patched()
    for (change in packet.getJSONArray("changes").objects()) {
        val uid = change.getString("id")
        val version = change.getJSONObject("version")
        version.validateClock()
        require(uid.isNotBlank() && seen.add(uid) && !version.has("changedIn"))
        val prior = existing[uid]
        val old = clocks.optJSONObject(uid)
        val row = change.optJSONObject("row")
        if (version.has("deletedAt")) require(row == null)
        else
            require(
                row != null &&
                    row.str("id") == uid &&
                    !row.has("deletedAt") &&
                    !row.has("receiptPhotos") &&
                    !row.has("source")
            )
        if (
            (prior != null || old != null) && compareRecord(change, versioned(uid, prior, old)) <= 0
        ) {
            kept++
            continue
        }
        clocks.put(uid, version.patched("changedIn" to b.revision + 1))
        if (version.has("deletedAt")) {
            deleted++
            if (version.flag("purged")) {
                existing.remove(uid)
                marks.remove(uid)
                prior?.str("localID")?.let { marks.remove(it) }
            } else if (prior != null)
                existing[uid] = prior.patched("deletedAt" to version.str("deletedAt"))
        } else {
            if (prior == null || prior.has("deletedAt")) fresh++ else edited++
            existing[uid] =
                row!!.patched(
                    "receiptPhotos" to prior?.opt("receiptPhotos"),
                    "source" to prior?.opt("source"),
                )
        }
    }
    val live =
        existing.values.filterNot { it.has("deletedAt") }.sortedByDescending { it.str("date") }
    for (r in live) if (r.str("ref").isNotBlank() && r.str("type") == "退款") {
        val parent = existing[r.str("ref")]
        require(parent?.str("type") == "支出" && !parent.has("deletedAt")) { "退款与原单存在冲突，未写入" }
    }
    val updates =
        b.raw.patched(
            "rows" to live.array(),
            "trash" to existing.values.filter { it.has("deletedAt") }.array(),
            "syncVersions" to clocks,
            "pendingExpenses" to marks,
            "driveReceipts" to receipts.patched(sender to maxOf(end, cursor)),
        )
    if (pairing) updates.put("cloudBookId", scope)
    checkedBook(updates)
    return ImportReview(
        b,
        "核对同步包",
        (if (pairing) "将与此账本配对。\n" else "") +
            "新增或恢复 $fresh 笔，更新 $edited 笔，合并删除标记 $deleted 个，保留本机 $kept 笔。",
        changes = updates,
        amount = fresh + edited + deleted,
        skipped = kept,
    )
}
