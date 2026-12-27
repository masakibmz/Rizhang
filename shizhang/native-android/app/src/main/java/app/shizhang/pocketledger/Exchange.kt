package app.shizhang.pocketledger

import android.content.Intent
import android.provider.OpenableColumns
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.animation.*
import androidx.compose.animation.core.*
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.shape.*
import androidx.compose.foundation.text.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.*
import androidx.compose.ui.platform.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.input.*
import androidx.compose.ui.text.style.*
import androidx.compose.ui.unit.*
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*

private fun RzState.readTable(
    matrix: List<List<String>>,
    file: String,
    overrides: Map<String, Rate> = emptyMap(),
) {
    val snapshot = book
    runJob({ runCatching { parseTable(matrix, snapshot, file, overrides) } }) { result ->
        result
            .onSuccess { open("import", item = it) }
            .onFailure { err ->
                if (err is MissingRate) {
                    val code = err.code
                    choose(
                        Choice("$code 缺少汇率", listOf("使用最新参考汇率", "手动填写汇率")) { choice ->
                            fun apply(rate: Rate?) {
                                if (rate == null) say("汇率无效，请检查网络或手动输入")
                                else readTable(matrix, file, overrides + (code to rate))
                            }
                            if (choice.startsWith("使用")) runJob({ fetchRate(code) }) { apply(it) }
                            else
                                prompt("1 $code 可换多少人民币", hint = "最多 8 位小数", numeric = true) { v ->
                                    apply(Rate.parse(v))
                                }
                        }
                    )
                } else error(err)
            }
    }
}

@Composable
fun ExchangeScreen(mode: String) {
    val s = rz
    val b = bk
    val context = LocalContext.current
    val resolver = context.contentResolver
    val sync = mode == "sync"
    val preferences = context.getSharedPreferences("transfer", 0)
    var kind by rememberPage("kind") { mutableStateOf("") }
    var cursor by
        remember(s.active) { mutableLongStateOf(preferences.getLong("cursor." + s.active, -1)) }
    val sender =
        remember(s.active) {
            val key = "sender." + s.active
            preferences.getString(key, null)
                ?: uuid().also { preferences.edit().putString(key, it).apply() }
        }
    var archives by rememberPage("archives") { mutableStateOf(s.files.archives()) }
    val save =
        rememberLauncherForActivityResult(ActivityResultContracts.StartActivityForResult()) { result
            ->
            val uri = result.data?.data
            if (result.resultCode == android.app.Activity.RESULT_OK && uri != null) {
                val id = s.active
                val snapshot = b
                val selected = kind
                val exported =
                    snapshot.rows.filter {
                        it.type != "退款" &&
                            (selected != "new" ||
                                it.data.str("origin") == "local" && !it.data.has("sent"))
                    }
                s.runJob({
                    val bytes =
                        when (selected) {
                            "backup" -> s.files.export(snapshot, id)
                            "all",
                            "new" -> exportCsv(exported)
                            "full",
                            "delta" ->
                                syncPacket(
                                    snapshot,
                                    id,
                                    sender,
                                    if (selected == "delta") cursor else -1,
                                )
                            else -> error("请选择导出类型")
                        }
                    val output = requireNotNull(resolver.openOutputStream(uri, "wt")) { "无法写入所选目录" }
                    output.use {
                        it.write(bytes)
                        it.flush()
                    }
                    check(resolver.openInputStream(uri)?.bounded()?.contentEquals(bytes) == true) {
                        "导出文件回读失败，请重试"
                    }
                }) {
                    if (selected == "delta" || selected == "full") {
                        cursor = snapshot.revision
                        preferences.edit().putLong("cursor.$id", cursor).apply()
                    }
                    if (selected == "new" && exported.isNotEmpty() && s.book === snapshot) {
                        s.ask("已成功导出", "在钱迹核对后再标记，标记的记录下次不会重复导出。", "标记已回导") {
                            val ids = exported.map { it.id }.toSet()
                            s.change("标记已保存") {
                                updatedRows(
                                    rows.map {
                                        if (it.id in ids) it.data.patched("sent" to now())
                                        else it.data
                                    }
                                )
                            }
                        }
                    } else s.say("文件已导出并通过回读核对")
                }
            }
        }
    fun export(key: String) {
        if (
            key == "new" &&
                b.rows.none {
                    it.type != "退款" && it.data.str("origin") == "local" && !it.data.has("sent")
                }
        ) {
            s.say("没有未回导的本机记录")
            return
        }
        if (key == "delta" && (cursor < 0 || cursor > b.revision)) {
            s.say("请先导出全部流水")
            return
        }
        if (key == "delta" && cursor == b.revision) {
            s.say("没有新的变更")
            return
        }
        kind = key
        val csv = key in listOf("new", "all")
        val label =
            mapOf(
                    "full" to "全量同步",
                    "delta" to "增量同步",
                    "new" to "新增账单",
                    "all" to "全部账单",
                    "backup" to "完整备份",
                )
                .getValue(key)
        save.launch(
            Intent(Intent.ACTION_CREATE_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE)
                .setType(if (csv) "text/csv" else "application/json")
                .putExtra(Intent.EXTRA_TITLE, "日账-$label-${today()}.${if(csv)"csv" else "json"}")
        )
    }
    val open =
        rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
            if (uri != null) {
                val original = b
                val id = s.active
                val action = kind
                s.runJob<() -> Unit>({
                    val input = requireNotNull(resolver.openInputStream(uri)) { "无法打开文件" }
                    val raw = input.bounded(if (action == "table") 25_000_000 else MAX_DOCUMENT)
                    val name =
                        resolver
                            .query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)
                            ?.use { if (it.moveToFirst()) it.getString(0) else null } ?: "账单"
                    when (action) {
                        "table" -> {
                            val table =
                                if (raw.size > 2 && raw[0] == 80.toByte() && raw[1] == 75.toByte())
                                    xlsxRows(raw)
                                else csvRows(raw.toString(Charsets.UTF_8).removePrefix("\uFEFF"))
                            ({ s.readTable(table, name) })
                        }
                        "restore" -> {
                            val backup = unpackBackup(raw)
                            val review =
                                ImportReview(
                                    original,
                                    "恢复到空账本",
                                    "流水 ${backup.book.rows.size} 笔 · 账户 ${backup.book.allAccounts.size} 个 · 图片 ${backup.photos.size} 张",
                                    backup = backup,
                                )
                            ({ s.open("import", item = review) })
                        }
                        else -> {
                            val review = mergeSyncPacket(original, id, raw)
                            ({ s.open("import", item = review) })
                        }
                    }
                }) { callback ->
                    callback()
                }
            }
        }
    fun pick(key: String) {
        kind = key
        open.launch(arrayOf("*/*"))
    }
    var requested by rememberPage("requested") { mutableStateOf(false) }
    LaunchedEffect(Unit) {
        if (mode == "import" && !requested) {
            requested = true
            pick("table")
        }
    }
    val backupMode = mode == "backup"
    SheetPage(if (sync) "多设备同步" else if (backupMode) "本机自动备份" else "导入与导出") {
        Section("当前账本 · ${s.bookTitle}")
        if (sync) {
            CardBox {
                Option("导出全部流水", "首次配对", "Upload") { export("full") }
                Line()
                Option("导出增量包", if (cursor < 0) "先导出全量" else "上次导出后", "FileJson") {
                    export("delta")
                }
                Line()
                Option("合并同步包", "核对后写入", "Download") { pick("sync") }
            }
            Hint("可通过系统文件选择器在日账设备之间交换同步包。默认账本与默认账本合并，其他账本首次配对时请新建空账本，再合并全量包。漏过增量时重新导出全量。")
            Hint("只同步流水与删除标记。预算、初始余额、照片和设置请用完整备份迁移。同步文件为明文，请只选择可信来源。")
        } else if (!backupMode) {
            TransferCard("从钱迹导入或同步", "原始 XLSX 或 UTF-8 CSV，先核对再写入", "Download") { pick("table") }
            TransferCard("导出新增账单", "仅本机新增且未标记回导的记录", "Upload") { export("new") }
            TransferCard("导出全部账单", "钱迹模板 · 回导时请核对重复记录", "FileSpreadsheet") { export("all") }
            Gap()
            TransferCard(
                "本机自动备份",
                when (b.raw.optInt("androidBackupDays")) {
                    1 -> "每天"
                    7 -> "每周"
                    else -> "已关闭"
                },
                "Clock",
            ) {
                s.open("exchange", "backup")
            }
            TransferCard("备份完整账本", "保留照片、预算、账户和校准历史", "Archive") { export("backup") }
            TransferCard("恢复到空账本", "支持日账完整 JSON 备份", "RotateCcw") { pick("restore") }
            TransferCard("多设备同步", "全量、增量与同步包合并", "Cloud") { s.open("exchange", "sync") }
            Hint("导出模板按人民币计，时间保留到分钟，不含关联退款。完整备份为明文，请妥善保存。")
            if (b.raw.objects("history").isNotEmpty()) {
                Section("导入记录")
                for (r in b.raw.objects("history").asReversed()) {
                    CardBox {
                        Column(Modifier.padding(15.dp)) {
                            T(r.str("name"), 16, pal.ink, Semi)
                            T(
                                "新增 ${r.long("count")} 笔 · 更新 ${r.long("updates")} 笔 · 匹配 ${r.long("matched")} 笔",
                                14,
                                pal.muted,
                            )
                            T(r.str("date"), 13, pal.muted)
                        }
                    }
                    Gap(8)
                }
            }
        } else {
            Section("本机自动备份")
            val policy = listOf("关闭", "每天", "每周")
            val index = listOf(0, 1, 7).indexOf(b.raw.optInt("androidBackupDays")).coerceAtLeast(0)
            Segments(policy, index, Modifier.fillMaxWidth()) { n ->
                s.change(after = { s.tick() }) {
                    raw.patched("androidBackupDays" to listOf(0, 1, 7)[n])
                }
            }
            Gap()
            CardBox {
                Option("立即备份", "保留最近三份", "Save") {
                    val id = s.active
                    s.runJob({
                        s.files.archive(b, id)
                        s.files.archives()
                    }) {
                        archives = it
                        s.say("本机备份完成")
                    }
                }
                for (f in archives) {
                    val label =
                        LocalDateTime.ofInstant(
                                Instant.ofEpochMilli(f.lastModified()),
                                ZoneId.systemDefault(),
                            )
                            .format(timestamp)
                    Line()
                    Option(label.take(16), "恢复", "Clock") {
                        s.runJob({ unpackBackup(f.inputStream().bounded()) }) { backup ->
                            s.open(
                                "import",
                                item =
                                    ImportReview(
                                        b,
                                        "本机备份",
                                        "${backup.book.rows.size} 笔流水 · ${backup.photos.size} 张图片",
                                        backup = backup,
                                    ),
                            )
                        }
                    }
                }
            }
            Hint("每天或每周在前台检查。本机副本会随卸载清除，换机前请另行导出。")
        }
    }
}

@Composable
fun ImportScreen(review: ImportReview) {
    val s = rz
    val b = bk
    var replace by rememberPage("replace") { mutableStateOf(false) }
    var updateSource by rememberPage("update") { mutableStateOf(false) }
    var link by rememberPage("link") { mutableStateOf(false) }
    val backup = review.backup
    val packet = review.changes
    fun commit() {
        if (b !== review.snapshot) {
            s.say("账本已更新，请重新选择文件")
            return
        }
        when {
            backup != null -> s.restore(backup)
            packet != null -> s.change("同步完成", back = true) { packet }
            review.rows.isNotEmpty() || replace || updateSource ->
                s.change("导入完成", back = true) { review.applyTable(replace, updateSource, link) }
            else -> s.pop()
        }
    }
    SheetPage(review.title) {
        CardBox {
            Column(Modifier.padding(18.dp)) {
                T("${s.bookTitle}  ·  ${b.rows.size} 笔", 15, pal.muted)
                Gap()
                T(review.summary, 18, pal.ink, Semi, lines = 7)
            }
        }
        if (backup != null)
            Hint(if (backup.verified) "已通过备份完整性校验。请确认这是自己的备份。" else "旧版备份没有校验码，请仅恢复可信文件。")
        if (review.issues.isNotEmpty()) {
            Hint("请修正以下错误后重新选择文件，未写入任何数据。")
            review.issues.forEach {
                T(it, 14, pal.red, modifier = Modifier.padding(8.dp), lines = 3)
            }
            return@SheetPage
        }
        if (backup == null && packet == null) {
            val (local, source) =
                remember(review) { review.conflicts.partition(review::localConflict) }
            val fresh = review.rows.filterNot { link && it.id in review.matchedReturns }
            Gap()
            CardBox {
                Row(Modifier.padding(horizontal = 8.dp, vertical = 16.dp)) {
                    for ((label, n) in
                        listOf(
                            "新增" to fresh.size,
                            "相同" to review.identical,
                            "有变更" to source.size,
                            "本机已改" to local.size,
                        )) {
                        Column(
                            Modifier.weight(1f),
                            horizontalAlignment = Alignment.CenterHorizontally,
                        ) {
                            FitLabel(n.toString(), 22, if (n > 0) pal.tint else pal.ink, Bold)
                            FitLabel(label, 13, pal.muted)
                        }
                    }
                }
            }
            fun show(title: String, list: List<Bill>) {
                s.open("diff", item = Difference(title, review, list))
            }
            if (source.isNotEmpty()) {
                Section("钱迹变更", "查看 ${source.size} 笔") { show("钱迹变更", source) }
                Segments(
                    listOf("只补新增", "同步钱迹变更"),
                    if (updateSource) 1 else 0,
                    Modifier.fillMaxWidth(),
                ) {
                    updateSource = it == 1
                }
            }
            if (local.isNotEmpty()) {
                Section("本机冲突", "查看 ${local.size} 笔") { show("本机修改", local) }
                Segments(
                    listOf("保留本机修改", "用文件覆盖"),
                    if (replace) 1 else 0,
                    Modifier.fillMaxWidth(),
                ) {
                    replace = it == 1
                }
            }
            if (review.matchedReturns.isNotEmpty()) {
                Section("可能已回导", "核对 ${review.matchedReturns.size} 笔") {
                    show("核对回导", review.rows.filter { it.id in review.matchedReturns })
                }
                Segments(listOf("视为不同账单", "关联已回导账单"), if (link) 1 else 0, Modifier.fillMaxWidth()) {
                    link = it == 1
                }
                Hint("关联只用于已标记回导且导出字段一一匹配的记录，保留原照片及本机编号。")
            }
        }
        val fresh = review.rows.filterNot { link && it.id in review.matchedReturns }
        if (fresh.isNotEmpty()) {
            val total = fresh.sumBills()
            Gap()
            CardBox {
                MoneyOption("新增支出", money(total.expense, b.hidden))
                MoneyOption("新增收入", money(total.income, b.hidden))
            }
            Section("新增预览")
            CardBox {
                for (r in fresh.take(12)) MoneyOption(
                    r.day + " · " + r.label,
                    money(r.amount, b.hidden),
                )
            }
        }
        Gap(22)
        val label =
            when {
                backup != null -> "确认恢复"
                packet != null -> "确认合并"
                else -> "完成核对"
            }
        CTA(label) {
            if (backup != null || packet != null || replace || updateSource || link)
                s.ask(
                    "$label？",
                    if (packet != null || backup != null) review.summary
                    else
                        "新增 ${fresh.size} 笔，更新 ${review.conflicts.count{if(review.localConflict(it))replace else updateSource}} 笔，关联 ${review.rows.size-fresh.size} 笔。",
                    label,
                    replace,
                ) {
                    commit()
                }
            else commit()
        }
    }
}
