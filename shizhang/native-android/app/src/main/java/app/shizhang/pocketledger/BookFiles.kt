package app.shizhang.pocketledger

import java.io.File
import java.io.FileOutputStream
import java.io.InputStream
import java.nio.file.Files
import java.nio.file.StandardCopyOption
import java.time.LocalDateTime
import java.util.Base64
import java.util.Locale
import java.util.zip.CRC32
import org.json.JSONArray
import org.json.JSONObject

const val MAX_DOCUMENT = 100_000_000

fun InputStream.bounded(limit: Int = MAX_DOCUMENT): ByteArray = use { source ->
    val output = java.io.ByteArrayOutputStream()
    val buf = ByteArray(65536)
    while (true) {
        val count = source.read(buf)
        if (count < 0) break
        require(output.size() + count <= limit) { "文件超出允许大小" }
        output.write(buf, 0, count)
    }
    output.toByteArray()
}

// Mirror the typed, little-endian CRC32 used in native-ios/BackupFormat.h.
// This is a corruption check only. Restore only user-selected local files.
fun backupCheck(value: Any): String {
    val crc = CRC32()
    fun token(type: Char, n: Long) {
        crc.update(type.code)
        for (i in 0..7) crc.update((n ushr (8 * i)).toInt() and 255)
    }
    fun fold(v: Any?, depth: Int) {
        require(depth <= 32) { "备份层级过深" }
        when (v) {
            is JSONObject -> {
                token('{', v.length().toLong())
                v.keys().asSequence().sorted().forEach {
                    fold(it, depth + 1)
                    fold(v.opt(it), depth + 1)
                }
            }
            is JSONArray -> {
                token('[', v.length().toLong())
                for (i in 0 until v.length()) fold(v.opt(i), depth + 1)
            }
            is String -> {
                val data = v.toByteArray()
                token('s', data.size.toLong())
                crc.update(data)
            }
            is Number -> token('n', (if (v.toDouble() == 0.0) 0.0 else v.toDouble()).toBits())
            is Boolean -> token('n', (if (v) 1.0 else 0.0).toBits())
            else -> token('0', 0)
        }
    }
    fold(value, 0)
    return String.format(Locale.ROOT, "crc32-%08x", crc.value)
}

private fun JSONObject.intField(key: String, min: Long = 0, max: Long = MAX_MONEY): Long {
    val v = opt(key)
    require(
        v is Number &&
            v.toDouble().isFinite() &&
            v.toLong() in min..max &&
            v.toLong().toDouble() == v.toDouble()
    ) {
        "无效数字字段 $key"
    }
    return v.toLong()
}

fun checkedBook(raw: JSONObject): Book {
    require(
        raw.str("format") == FORMAT &&
            raw.str("baseCurrency", BASE) == BASE &&
            raw.str("theme") in listOf("auto", "light", "dark")
    ) {
        "无法识别账本格式"
    }
    raw.intField("revision", 0, 9_007_199_254_740_990L)
    raw.intField("budget")
    require(
        raw.opt("account") is String &&
            raw.opt("balances") is JSONObject &&
            raw.opt("history") is JSONArray &&
            raw.opt("rows") is JSONArray
    )
    for (k in
        listOf(
            "wallet",
            "purgedAccounts",
            "debtBases",
            "fxRates",
            "pendingExpenses",
            "categoryPrefs",
            "syncVersions",
            "driveReceipts",
            "extraCats",
            "extraItems",
        )) require(!raw.has(k) || raw.opt(k) is JSONObject)
    for (k in
        listOf(
            "trash",
            "savingGoals",
            "savingPlans",
            "savingJournal",
            "adjustments",
            "hiddenCards",
            "removedAccounts",
            "worthExcluded",
            "cardOrder",
        )) require(!raw.has(k) || raw.opt(k) is JSONArray)
    for (k in listOf("balances", "debtBases")) {
        val b = raw.dict(k)
        for (name in b.keys()) b.intField(name, -9_007_199_254_740_991L, 9_007_199_254_740_991L)
    }
    val result = Book(raw)
    for (key in result.purged.keys())
        require(key.isNotBlank() && result.purged.str(key).isNotBlank() && key !in result.removed)
    for (account in result.wallet.keys()) {
        val w = result.wallet.getJSONObject(account)
        require(account.isNotBlank() && (!w.has("cardArtwork") || isId(w.str("cardArtwork"))))
        if (w.has("creditLimit")) w.intField("creditLimit")
    }
    for (currency in result.rates.keys()) Rate.from(result.rates.getJSONObject(currency))
    val seen = hashSetOf<String>()
    for (row in result.rows + result.trash) {
        val obj = row.data
        require(row.id.isNotBlank() && seen.add(row.id) && row.type in kinds) { "流水类型或编号无效" }
        for (k in
            listOf(
                "origin",
                "date",
                "category",
                "sub",
                "from",
                "to",
                "flag",
                "ref",
                "note",
                "tags",
                "image",
            )) require(obj.opt(k) is String)
        for (k in listOf("amount", "fee", "coupon")) obj.intField(k)
        LocalDateTime.parse(row.date, timestamp)
        require(row.photos.all(::isId) && row.photos.size <= 256)
        if (row.currency != BASE) {
            val q = requireNotNull(row.rate)
            require(
                row.currency.matches(Regex("[A-Z]{3}")) && q.convert(row.original) == row.amount
            )
            require(
                q.convert(row.originalFee) == row.fee && q.convert(row.originalCoupon) == row.coupon
            )
        } else require(row.rate == null)
    }
    require(result.rows.none { it.data.has("deletedAt") })
    for (row in result.trash) LocalDateTime.parse(row.data.str("deletedAt"), timestamp)
    for (event in result.journal) {
        require(event.str("goal").isNotEmpty() && event.str("account").isNotEmpty())
        event.intField("delta", -MAX_MONEY)
        LocalDateTime.parse(event.str("date"), timestamp)
    }
    for (goal in result.goals) {
        require(goal.str("id").isNotEmpty() && goal.str("name").isNotBlank())
        goal.intField("target")
    }
    for (plan in result.plans) {
        plan.intField("amount", 1)
        plan.intField("cycle", 0, 3)
        LocalDateTime.parse(plan.str("first"), timestamp)
        if (plan.flag("enabled")) LocalDateTime.parse(plan.str("next"), timestamp)
    }
    validateVersions(result)
    return result
}

fun Book.photoIds(): Set<String> = buildSet {
    for (k in wallet.keys()) wallet.dict(k).str("cardArtwork").takeIf(::isId)?.let { add(it) }
    (rows + trash).forEach { addAll(it.photos) }
}

fun checkedImage(bytes: ByteArray): ByteArray {
    require(
        bytes.size in 4..2_000_000 &&
            bytes[0] == (-1).toByte() &&
            bytes[1] == (-40).toByte() &&
            bytes[bytes.lastIndex - 1] == (-1).toByte() &&
            bytes.last() == (-39).toByte()
    ) {
        "照片格式无效"
    }
    return bytes
}

fun portable(book: Book, image: (String) -> ByteArray): ByteArray {
    val packed =
        book.raw.patched("backupVersion" to 1, "backupCheck" to null, "localPictures" to null)
    val pictures = JSONObject()
    var size = 0L
    for (key in book.photoIds()) {
        val data = checkedImage(image(key))
        size += data.size
        require(size <= 75_000_000) { "备份照片过大" }
        pictures.put(key, Base64.getEncoder().encodeToString(data))
    }
    if (pictures.length() > 0) packed.put("localPictures", pictures)
    packed.put("backupCheck", backupCheck(packed))
    return packed.toString().toByteArray().also {
        require(it.size <= MAX_DOCUMENT) { "备份超出 100 MB" }
    }
}

data class Backup(val book: Book, val photos: Map<String, ByteArray>, val verified: Boolean)

fun unpackBackup(bytes: ByteArray): Backup {
    require(bytes.size in 1..MAX_DOCUMENT)
    val input = JSONObject(String(bytes, Charsets.UTF_8).removePrefix("\uFEFF"))
    val check = input.str("backupCheck")
    if (input.has("backupVersion") || input.has("backupCheck")) {
        require(
            input.long("backupVersion") == 1L &&
                backupCheck(input.patched("backupCheck" to null)) == check
        ) {
            "备份完整性校验失败"
        }
    }
    val photos = input.dict("localPictures")
    var raw = input.patched("backupCheck" to null, "backupVersion" to null, "localPictures" to null)
    if (raw.long("displaySoundVersion") != 1L)
        raw = raw.patched("displaySoundVersion" to 1, "maskAmounts" to false, "muteEffects" to true)
    val book = checkedBook(raw)
    require(photos.keys().asSequence().toSet() == book.photoIds()) { "备份中缺少部分照片" }
    return Backup(
        book,
        book.photoIds().associateWith {
            checkedImage(Base64.getDecoder().decode(photos.getString(it)))
        },
        check.isNotBlank(),
    )
}

// All paths are either fixed or generated locally. Never interpret display names as file names.
fun writeAtomically(file: File, contents: ByteArray) {
    val parent = requireNotNull(file.parentFile)
    if (!parent.isDirectory) require(parent.mkdirs())
    val stage = File.createTempFile("rz-", ".pending", parent)
    try {
        FileOutputStream(stage).use {
            it.write(contents)
            it.fd.sync()
        }
        require(contents.contentEquals(stage.readBytes())) { "文件回读校验失败" }
        Files.move(
            stage.toPath(),
            file.toPath(),
            StandardCopyOption.ATOMIC_MOVE,
            StandardCopyOption.REPLACE_EXISTING,
        )
    } finally {
        stage.delete()
    }
}

data class LocalBook(val id: String, val name: String, val created: String) {
    fun toJson() =
        json(
            "id" to id,
            "name" to name,
            "createdAt" to created,
            "baseCurrency" to BASE,
            "icon" to "book.closed",
        )
}

private const val REMOVING = ".removing-"

class BookFiles(
    private val root: File,
    private val clearPreferences: (String) -> Unit = {},
    private val writeIndex: (File, ByteArray) -> Unit = ::writeAtomically,
) {
    var recoveryRequired = false
        private set

    private fun file(id: String, name: String): File {
        require(id == "default" || isId(id))
        return File(File(root, id), name)
    }

    private fun slot(id: String, revision: Long) = file(id, "slot${revision%2}.json")

    private val index = File(root, "books.json")
    private val recovery = File(root, "books.recovery.json")
    var books: List<LocalBook> = emptyList()
        private set

    var active = "default"
        private set

    var current = Book(newBook())
        private set

    private fun readIndex(f: File): Pair<List<LocalBook>, String> {
        val obj = JSONObject(f.readText())
        val list = obj.objects("books").map {
            LocalBook(it.str("id"), it.str("name"), it.str("createdAt"))
        }
        val selected = obj.str("activeBookId")
        require(list.map { it.id }.distinct().size == list.size &&
            list.all { (it.id == "default" || isId(it.id)) && it.name.isNotBlank() } &&
            list.any { it.id == selected } && list.any { it.id == "default" })
        return list to selected
    }

    @Synchronized
    fun open(): Book {
        if (!index.exists() && !recovery.exists()) {
            require(root.listFiles()?.none { isId(it.name) || it.name.startsWith(REMOVING) } != false) {
                "索引缺失，已暂停写入"
            }
            if (!slot("default", 0).exists() && !slot("default", 1).exists())
                writeAtomically(slot("default", 0), newBook().toString().toByteArray())
            publishIndex(listOf(LocalBook("default", "默认账本", now())), "default")
        }
        val state = runCatching { readIndex(index) }.getOrElse {
            val saved = runCatching { readIndex(recovery) }.getOrNull()
                ?: error("账本索引损坏，已停止写入。请勿卸载应用。")
            writeAtomically(index, recovery.readBytes())
            saved
        }
        books = state.first
        active = state.second
        for (stage in checkNotNull(root.listFiles())) {
            if (!stage.name.startsWith(REMOVING)) continue
            val id = stage.name.removePrefix(REMOVING)
            if (!isId(id) || !Files.isDirectory(stage.toPath(), java.nio.file.LinkOption.NOFOLLOW_LINKS)) continue
            val dir = File(root, id)
            if (books.any { it.id == id }) {
                check(!dir.exists()) { "账本目录冲突，已停止写入" }
                writeAtomically(recovery, index.readBytes())
                Files.move(stage.toPath(), dir.toPath(), StandardCopyOption.ATOMIC_MOVE)
            } else {
                // The primary index is the commit point. Retry interrupted cleanup.
                runCatching { clearPreferences(id); unlinkStage(stage) }
            }
        }
        current = read(active)
        recoveryRequired = false
        return current
    }

    // Never follow links out of the staged directory. Keep its name until
    // the last child is gone so open() can resume an interrupted purge.
    private fun unlinkStage(file: File) {
        if (Files.isDirectory(file.toPath(), java.nio.file.LinkOption.NOFOLLOW_LINKS))
            checkNotNull(file.listFiles()).forEach(::unlinkStage)
        Files.delete(file.toPath())
    }

    @Synchronized
    fun deleteBook(id: String, expected: List<LocalBook>, expectedActive: String): Book {
        check(!recoveryRequired && expected === books && active == expectedActive &&
            readIndex(index) == (books to active)) { "账本列表已变化，请重新确认" }
        require(isId(id) && books.size > 1 && books.any { it.id == id }) {
            "不能删除默认账本或最后一本账本"
        }
        val remaining = books.filterNot { it.id == id }
        val (nextId, loaded) = if (id != active) active to current else
            remaining.firstNotNullOfOrNull { book ->
                runCatching { book.id to read(book.id) }.getOrNull()
            } ?: error("没有可正常读取的其他账本，原账本已保留")
        val dir = File(root, id)
        val stage = File(root, REMOVING + id)
        check(Files.isDirectory(dir.toPath(), java.nio.file.LinkOption.NOFOLLOW_LINKS) &&
            Files.notExists(stage.toPath(), java.nio.file.LinkOption.NOFOLLOW_LINKS)) { "账本目录异常" }
        val before = index.readBytes()
        val after = indexBytes(remaining, nextId)
        Files.move(dir.toPath(), stage.toPath(), StandardCopyOption.ATOMIC_MOVE)
        try {
            writeIndex(recovery, after)
            writeIndex(index, after)
            check(recovery.readBytes().contentEquals(after) && index.readBytes().contentEquals(after))
            clearPreferences(id)
        } catch (failure: Exception) {
            // Restore the authoritative copy before making the data visible again.
            val primary = runCatching {
                if (!index.exists() || !index.readBytes().contentEquals(before)) writeAtomically(index, before)
            }
            val mirror = runCatching { writeAtomically(recovery, before) }
            val restored = runCatching {
                primary.getOrThrow()
                Files.move(stage.toPath(), dir.toPath(), StandardCopyOption.ATOMIC_MOVE)
            }
            recoveryRequired = restored.isFailure || mirror.isFailure
            throw IllegalStateException(if (recoveryRequired) "账本索引未恢复，已暂停写入。请重启日账检查。"
                else "未删除账本，原账本已保留", failure)
        }
        books = remaining
        active = nextId
        current = loaded
        runCatching { unlinkStage(stage) }
        return loaded
    }

    private fun read(id: String): Book =
        (0L..1L)
            .mapNotNull { k ->
                runCatching { checkedBook(JSONObject(slot(id, k).readText())) }.getOrNull()
            }
            .maxByOrNull { it.revision } ?: error("两份账本都无法读取，已停止写入。请勿卸载应用。")

    private fun indexBytes(list: List<LocalBook>, id: String) =
        json("activeBookId" to id, "books" to list.map { it.toJson() }.array()).toString().toByteArray()

    private fun publishIndex(list: List<LocalBook>, id: String) {
        val bytes = indexBytes(list, id)
        writeAtomically(index, bytes)
        runCatching { writeAtomically(recovery, bytes) }
        books = list
        active = id
    }

    fun switch(id: String): Book {
        require(books.any { it.id == id })
        val loaded = read(id)
        publishIndex(books, id)
        current = loaded
        return loaded
    }

    fun nameBook(id: String?, title: String): Book {
        val s = title.trim()
        require(s.length in 1..32 && '\n' !in s && books.none { it.id != id && it.name == s }) {
            "请输入不重复的账本名称（1 至 32 字）"
        }
        if (id == null) {
            val uid = uuid()
            writeAtomically(slot(uid, 0), newBook().toString().toByteArray())
            val fresh = read(uid)
            publishIndex(books + LocalBook(uid, s, now()), uid)
            current = fresh
        } else {
            require(books.any { it.id == id })
            publishIndex(books.map { if (it.id == id) it.copy(name = s) else it }, active)
        }
        return current
    }

    // Stage new immutable JPEGs first. Only a successful slot publication
    // makes their ids reachable from the ledger, together with every release.
    internal fun publishEntry(raw: JSONObject, pictures: Map<String, ByteArray>): Book {
        if (pictures.isEmpty()) return publish(raw)
        val references = checkedBook(raw).photoIds()
        val created = mutableListOf<File>()
        try {
            for ((id, bytes) in pictures) {
                val target = photo(id)
                require(id in references && !target.exists()) { "账单图片已变化，请重新选择" }
                writeAtomically(target, checkedImage(bytes))
                created += target
            }
            return publish(raw)
        } catch (e: Exception) {
            created.forEach { it.delete() }
            throw e
        }
    }

    fun publish(raw: JSONObject): Book {
        val next = checkedBook(raw.patched("revision" to current.revision + 1))
        val body = next.raw.toString().toByteArray()
        require(body.size <= MAX_DOCUMENT) { "账本文件过大，未保存" }
        writeAtomically(slot(active, next.revision), body)
        current = next
        return next
    }

    fun photo(key: String, id: String = active): File {
        require(isId(key))
        return file(id, "pass-$key.jpg")
    }

    fun storePhoto(bytes: ByteArray): String {
        val key = uuid()
        writeAtomically(photo(key), checkedImage(bytes))
        return key
    }

    fun export(book: Book = current, id: String = active) =
        portable(book) { photo(it, id).readBytes() }

    fun restore(backup: Backup): Book {
        val b = current
        require(
            b.rows.isEmpty() &&
                b.trash.isEmpty() &&
                b.allAccounts.isEmpty() &&
                b.purged.length() == 0 &&
                b.goals.isEmpty() &&
                b.journal.isEmpty() &&
                b.plans.isEmpty() &&
                b.budget == 0L &&
                b.raw.objects("history").isEmpty() &&
                b.raw.dict("categoryPrefs").length() == 0 &&
                b.raw.objects("adjustments").isEmpty() &&
                b.raw.dict("extraCats").length() == 0 &&
                b.raw.dict("extraItems").length() == 0 &&
                b.raw.dict("syncVersions").length() == 0
        ) {
            "仅可恢复到空账本，请先新建账本"
        }
        val created = mutableListOf<File>()
        try {
            val ids =
                backup.photos.mapValues { (_, bytes) ->
                    storePhoto(bytes).also { created.add(photo(it)) }
                }
            var raw = backup.book.raw
            val wallet = raw.dict("wallet").patched()
            for (key in wallet.keys().asSequence().toList()) {
                val card = wallet.dict(key)
                val fresh = ids[card.str("cardArtwork")] ?: continue
                wallet.put(key, card.patched("cardArtwork" to fresh))
            }
            raw = raw.patched("wallet" to wallet)
            for (field in listOf("rows", "trash")) if (raw.has(field)) {
                raw.put(
                    field,
                    raw.objects(field)
                        .map { row ->
                            if (!row.has("receiptPhotos")) row
                            else
                                row.patched(
                                    "receiptPhotos" to
                                        row.strings("receiptPhotos")
                                            .map { ids.getValue(it) }
                                            .array()
                                )
                        }
                        .array(),
                )
            }
            val versions = raw.dict("syncVersions")
            val reset = JSONObject()
            for (uid in versions.keys()) reset.put(
                uid,
                versions.dict(uid).patched("changedIn" to current.revision + 1),
            )
            if (reset.length() > 0) raw.put("syncVersions", reset)
            return publish(raw)
        } catch (e: Exception) {
            created.forEach { it.delete() }
            throw e
        }
    }

    fun archives(): List<File> =
        file(active, "backups")
            .listFiles()
            ?.filter { it.name.matches(Regex("backup-[0-9]+\\.json")) }
            ?.sortedByDescending { it.name }
            .orEmpty()

    @Synchronized
    fun archive(book: Book, id: String) {
        check(!recoveryRequired && books.any { it.id == id }) { "账本已变化" }
        val dir = file(id, "backups")
        val bytes = export(book, id)
        unpackBackup(bytes)
        writeAtomically(File(dir, "backup-${System.currentTimeMillis()}.json"), bytes)
        dir.listFiles()
            ?.filter { it.name.matches(Regex("backup-[0-9]+\\.json")) }
            ?.sortedByDescending { it.name }
            ?.drop(3)
            ?.forEach { it.delete() }
    }
}
