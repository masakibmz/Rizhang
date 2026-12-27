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
                                input =
                                    Input("1 $code 可换多少人民币", hint = "最多 8 位小数", numeric = true) { v
                                        ->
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
                        s.question =
                            Question("已成功导出", "在钱迹核对后再标记，标记的记录下次不会重复导出。", "标记已回导") {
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
    SheetPage(if (sync) "多设备同步" else "导入与导出") {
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
        } else {
            CardBox {
                Option("从钱迹导入", "XLSX · CSV", "Download") { pick("table") }
                Line()
                Option("导出新增账单", "钱迹模板", "Upload") { export("new") }
                Line()
                Option("导出全部账单", "钱迹模板", "FileSpreadsheet") { export("all") }
            }
            Hint("先预览再写入。导出模板以人民币计，时间保留到分钟，不含关联退款。")
            Gap()
            Section("完整账本")
            CardBox {
                Option("备份完整账本", "JSON", "FileJson") { export("backup") }
                Line()
                Option("恢复到空账本", "日账备份", "Archive") { pick("restore") }
                Line()
                Option("多设备同步", "文件同步", "Cloud") { s.open("exchange", "sync") }
            }
            Hint("完整备份保留账户、照片、预算、存钱计划及回收站。请妥善保存明文文件。只允许恢复到空账本。")
            Gap()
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
            if (b.raw.objects("history").isNotEmpty()) {
                Section("导入记录")
                CardBox {
                    for (r in b.raw.objects("history").asReversed()) Option(
                        r.str("name"),
                        "${r.long("count")} 笔 · ${r.str("date").take(10)}",
                    )
                }
            }
        }
    }
}

@Composable
fun ImportScreen(review: ImportReview) {
    val s = rz
    val b = bk
    var replace by rememberPage("replace") { mutableStateOf(false) }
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
            review.rows.isNotEmpty() || replace ->
                s.change("导入完成", back = true) { review.applyTable(replace) }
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
        if (review.conflicts.isNotEmpty()) {
            Gap()
            CardBox { Toggle("使用文件中的变更", replace, "默认保留本机已存在的记录") { replace = it } }
            Section("有变更的记录")
            CardBox {
                for (r in review.conflicts.take(30)) {
                    val old = b.byId[r.id] ?: continue
                    Column(Modifier.padding(14.dp)) {
                        T(r.day + "  " + r.label, 15, pal.ink, Semi)
                        T("本机 ${money(old.amount,b.hidden)} · ${old.note}", 13, pal.muted)
                        T("文件 ${money(r.amount,b.hidden)} · ${r.note}", 13, pal.muted)
                    }
                    Line()
                }
            }
        }
        if (review.rows.isNotEmpty()) {
            val total = review.rows.sumBills()
            Gap()
            CardBox {
                Option("新增支出", money(total.expense, b.hidden))
                Option("新增收入", money(total.income, b.hidden))
            }
            Section("新增预览")
            CardBox {
                for (r in review.rows.take(12)) Option(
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
            if (backup != null || packet != null || replace)
                s.question = Question("$label？", review.summary, label, replace) { commit() }
            else commit()
        }
    }
}
