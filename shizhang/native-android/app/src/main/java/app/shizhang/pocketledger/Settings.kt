package app.shizhang.pocketledger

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

fun RzState.budgetDialog() {
    if (book.hidden && book.budget > 0) {
        say("请先显示金额，再编辑已有预算")
        return
    }
    prompt("月度预算（元）", if (book.budget > 0) decimal(book.budget) else "", "留空取消预算", true) { text ->
        val value = parseCents(text.ifEmpty { "0" })
        if (value == null) say("请输入有效金额") else patch("budget" to value, message = "预算已保存")
    }
}

@Composable
internal fun RemovedAccountsScreen() {
    val s = rz
    val b = bk
    Column {
        SheetHeader("已删除账户")
        LazyColumn(
            Modifier.fillMaxSize().padding(horizontal = 16.dp),
            verticalArrangement = Arrangement.spacedBy(10.dp),
        ) {
            if (b.removed.isEmpty()) item { Placeholder("没有已删除账户") }
            items(b.removed.toList().asReversed(), key = { it }) { key ->
                val name = b.accountName(key)
                val next = b.restoredTitle(key)
                val balance = b.balance(key)?.let { money(it, b.hidden) } ?: "未填写"
                CardBox {
                    Row(Modifier.fillMaxWidth().padding(16.dp), verticalAlignment = Alignment.CenterVertically) {
                        Tile(s.badge(key), 36)
                        Space(12)
                        Column(Modifier.weight(1f)) {
                            FitLabel(name, 16, pal.ink, Semi)
                            T("${s.typeName(b.accountType(key))} · ${b.activityCounts[key] ?: 0} 笔", 13, pal.muted)
                        }
                        Space(10)
                        T(balance, 15, pal.ink, Medium)
                    }
                    Line()
                    Row(Modifier.fillMaxWidth()) {
                        Box(Modifier.weight(1f).height(48.dp).hit("恢复账户") {
                            val detail = if (name == next) "恢复原余额、卡面和关联流水。"
                                else "已有同名账户，恢复后将命名为「$next」。"
                            s.ask("恢复「$name」？", detail, "恢复账户") {
                                s.change("已恢复账户", back = b.removed.size == 1) {
                                    require(this === b) { "账户已变化，请重新选择" }
                                    setRemoved(key, false)
                                }
                            }
                        }, contentAlignment = Alignment.Center) { T("恢复账户", 15, pal.tint, Semi) }
                        Box(Modifier.weight(1f).height(48.dp).hit("永久删除") {
                            s.ask("永久删除「$name」？",
                                "该账户、余额、卡面和关联的自动存钱计划将无法恢复。历史账单会保留，同名账户不受影响。",
                                "永久删除", true) {
                                s.change("账户已永久删除", back = b.removed.size == 1) {
                                    require(this === b) { "账户已变化，请重新选择" }
                                    purgeRemovedAccount(key)
                                }
                            }
                        }, contentAlignment = Alignment.Center) { T("永久删除", 15, pal.red, Medium) }
                    }
                }
            }
            item { Gap(20) }
        }
    }
}

@Composable
fun SettingsScreen() {
    val s = rz
    val b = bk
    var openPalette by remember { mutableStateOf(false) }
    var samples by remember { mutableStateOf(false) }
    var sample by remember { mutableIntStateOf(-1) }
    var hue by remember(b.raw.optInt("hue")) { mutableFloatStateOf(b.raw.optInt("hue") / 3.6f) }
    val level = motion
    val audio = LocalContext.current.getSystemService(android.media.AudioManager::class.java)
    var volume by
        remember(b.raw.optInt("effectVolume", 85)) {
            mutableFloatStateOf(b.raw.optInt("effectVolume", 85).toFloat())
        }
    SheetPage("设置") {
        Row(
            Modifier.fillMaxWidth().padding(horizontal = 4.dp, vertical = 11.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Image(
                androidx.compose.ui.res.painterResource(R.drawable.app_icon),
                null,
                Modifier.size(54.dp).clip(round(13)),
            )
            Space(13)
            Column {
                T("日账", 22, pal.ink, Heavy)
                T("${s.bookTitle}  ·  ${b.rows.size} 笔记录", 14, pal.muted)
            }
        }
        Gap()
        CardBox { Option("切换账本", s.bookTitle, "BookOpen") { s.open("books") } }
        Gap(9)
        CardBox { Option("多设备同步", "文件同步", "Cloud") { s.open("exchange", "sync") } }
        Gap(9)
        CardBox {
            Option("小组件", "桌面快捷记账", "LayoutGrid") {
                s.ask(
                    "日账 · 随手记",
                    "长按桌面空白处，找到小组件或桌面工具，搜索「日账」。支持查看今日支出和预算，拉宽后可直接打开截图和语音记账。锁屏入口由系统决定。",
                    "知道了",
                ) {}
            }
        }
        Gap()
        if (b.rows.isNotEmpty()) {
            CardBox { Option("账本概览", "${b.days.size} 天有记录", "ChartColumn") { s.open("overview") } }
            Gap()
        }
        CardBox {
            Option("导入与导出", "备份 · 恢复", "ArrowDownUp") { s.open("exchange") }
            Line(58)
            MoneyOption(
                "月度预算",
                if (b.budget > 0) money(b.budget, b.hidden) else "未设置",
                "ChartPie",
            ) {
                s.budgetDialog()
            }
            Line(58)
            Option("默认账户", b.accountName(b.defaultAccount).ifEmpty { "最近使用" }, "CreditCard") {
                s.choose(
                    Choice(
                        "默认账户",
                        listOf("") + b.accounts,
                        b.defaultAccount,
                        show = { b.accountName(it).ifEmpty { "最近使用" } },
                        mark = { it },
                    ) {
                        s.patch("account" to it, message = "默认账户已更新")
                    }
                )
            }
            Line(58)
            Option("账单回收站", if (b.trash.isEmpty()) "保留 30 天" else "${b.trash.size} 笔", "Trash2") {
                s.open("trash")
            }
        }
        if (b.removed.isNotEmpty()) {
            Gap()
            CardBox {
                Option("已删除账户", "${b.removed.size} 个", "Undo2") {
                    s.open("removedAccounts")
                }
            }
        }
        Gap()
        CardBox {
            Row(
                Modifier.padding(horizontal = 16.dp).height(58.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                T("外观", 16, pal.ink, Medium, Modifier.width(64.dp))
                val keys = listOf("auto", "light", "dark")
                Segments(
                    listOf("自动", "浅色", "深色"),
                    keys.indexOf(b.raw.str("theme")).coerceAtLeast(0),
                    Modifier.weight(1f),
                ) {
                    s.patch("theme" to keys[it])
                }
            }
            Line()
            Row(
                Modifier.padding(horizontal = 16.dp).height(58.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                T("动效", 16, pal.ink, Medium, Modifier.width(64.dp))
                Segments(
                    listOf("标准", "精简", "关闭"),
                    s.preferredMotion.coerceIn(0, 2),
                    Modifier.weight(1f),
                ) {
                    s.setMotion(it)
                }
            }
            Line()
            Option("主题色与收支配色", if (openPalette) "收起" else "选择", "Palette") {
                openPalette = !openPalette
            }
            AnimatedVisibility(
                openPalette,
                enter =
                    expandVertically(tween(level.ms(Motion.settle))) +
                        fadeIn(tween(level.ms(Motion.fade))),
                exit =
                    shrinkVertically(tween(level.ms(Motion.focus))) +
                        fadeOut(tween(level.ms(Motion.fade))),
            ) {
                Column {
                    Row(
                        Modifier.fillMaxWidth().padding(horizontal = 14.dp, vertical = 9.dp),
                        horizontalArrangement = Arrangement.SpaceBetween,
                    ) {
                        (if (pal.dark) nights else accents).forEachIndexed { i, value ->
                            Box(
                                Modifier.size(27.dp)
                                    .background(rgb(value), CircleShape)
                                    .clip(CircleShape)
                                    .hit("选择主题色") { s.patch("tint" to i) },
                                contentAlignment = Alignment.Center,
                            ) {
                                if (i == b.raw.optInt("tint"))
                                    Glyph("Check", 18, if (pal.dark) rgb(0x11151d) else Color.White)
                            }
                        }
                        Box(
                            Modifier.size(27.dp)
                                .clip(CircleShape)
                                .background(Color.hsv((hue * 3.6f).coerceIn(0f, 360f), .65f, .75f))
                                .hit("自定义主题色") {
                                    s.patch("tint" to 8, "hue" to (hue * 3.6f).roundToInt())
                                },
                            contentAlignment = Alignment.Center,
                        ) {
                            Glyph(
                                if (b.raw.optInt("tint") == 8) "Check" else "Plus",
                                17,
                                Color.White,
                            )
                        }
                    }
                    if (b.raw.optInt("tint") == 8)
                        Row(
                            Modifier.padding(horizontal = 15.dp),
                            verticalAlignment = Alignment.CenterVertically,
                        ) {
                            T("色相", 15)
                            Space()
                            VolumeTrack(
                                hue,
                                { hue = it },
                                Modifier.weight(1f),
                                { s.patch("hue" to (it * 3.6f).roundToInt().coerceIn(0, 360)) },
                                "色相",
                            )
                            Box(
                                Modifier.size(24.dp)
                                    .background(
                                        Color.hsv((hue * 3.6f).coerceIn(0f, 360f), .7f, .75f),
                                        CircleShape,
                                    )
                            )
                        }
                    Row(
                        Modifier.padding(12.dp),
                        horizontalArrangement = Arrangement.spacedBy(8.dp),
                    ) {
                        for (reverse in listOf(false, true)) {
                            val on = reverse == b.raw.flag("greenOut")
                            Column(
                                Modifier.weight(1f)
                                    .clip(round(14))
                                    .background(if (on) pal.soft else pal.paper)
                                    .border(1.dp, if (on) pal.tint else pal.line, round(14))
                                    .hit { s.patch("greenOut" to reverse) }
                                    .padding(10.dp)
                            ) {
                                FitLabel("支出   −100", 14, if (on) pal.expense else pal.income, Semi)
                                FitLabel("收入   +100", 14, if (on) pal.income else pal.expense, Semi)
                            }
                        }
                    }
                }
            }
        }
        Gap()
        CardBox {
            Toggle("常用分类优先", !b.raw.flag("fixedOrder")) { s.patch("fixedOrder" to !it) }
            Line()
            Toggle("隐藏金额", b.hidden) { s.setHidden() }
            Line()
            Toggle("记账成功反馈", !b.raw.flag("muteSaveFeedback"), "成功提示和触感") {
                s.patch("muteSaveFeedback" to !it)
            }
            Line()
            Toggle("金额按键轻振", !b.raw.flag("muteKeys")) { s.patch("muteKeys" to !it) }
            Line()
            Toggle("启动时打开记一笔", s.entryOnLaunch) { s.updateEntryOnLaunch(it) }
        }
        Gap()
        CardBox {
            Toggle("操作音效", !b.muted) { s.patch("muteEffects" to !it) }
            Line()
            Row(
                Modifier.height(56.dp).padding(horizontal = 16.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                T("音量", 15)
                Space(12)
                VolumeTrack(
                    volume,
                    onValue = { volume = it },
                    modifier = Modifier.weight(1f),
                    onCommit = { s.patch("effectVolume" to it.roundToInt()) },
                )
                T(
                    "${volume.roundToInt()}%",
                    14,
                    pal.muted,
                    modifier = Modifier.width(54.dp),
                    align = TextAlign.End,
                )
            }
            Option("试听", "仅手动播放", "Volume2") { samples = !samples }
            if (samples)
                Column {
                    Row(Modifier.padding(horizontal = 10.dp, vertical = 9.dp)) {
                        listOf("记账", "存钱", "卡片", "移除").forEachIndexed { i, label ->
                            T(
                                label,
                                14,
                                pal.tint,
                                Semi,
                                Modifier.weight(1f)
                                    .clip(round(14))
                                    .background(if (sample == i) pal.soft else Color.Transparent)
                                    .hit {
                                        sample = i
                                        s.sounds.play(i, b, true)
                                    }
                                    .padding(12.dp),
                                TextAlign.Center,
                            )
                        }
                    }
                    Hint(
                        when {
                            audio?.getStreamVolume(android.media.AudioManager.STREAM_MUSIC) == 0 ->
                                "媒体音量为 0，请用手机音量键调高"
                            b.muted -> "自动音效已关闭，仍可手动试听"
                            else -> "音效使用当前媒体输出，记账和翻卡时自动播放"
                        }
                    )
                }
        }
        Hint("账本默认保存在本机，卸载或换机前请逐本导出完整备份。")
        Gap(22)
        T(
            "日账  ·  ${BuildConfig.VERSION_NAME}  ( ${BuildConfig.VERSION_CODE} )",
            13,
            pal.muted,
            modifier = Modifier.fillMaxWidth(),
            align = TextAlign.Center,
        )
    }
}

@Composable
fun BooksScreen() {
    val s = rz
    SheetPage("我的账本") {
        s.books.forEach { info ->
            val current = info.id == s.active
            CardBox(if (current) Modifier.border(1.dp, pal.tint, round(22)) else Modifier) {
                Row(
                    Modifier.fillMaxWidth()
                        .height(74.dp)
                        .hit(info.name) { if (current) s.pop() else s.switchBook(info.id) }
                        .padding(horizontal = 14.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    Glyph(
                        if (current) "CircleCheck" else "BookOpen",
                        23,
                        if (current) pal.tint else pal.muted,
                    )
                    Space(14)
                    Column(Modifier.weight(1f)) {
                        T(info.name, 17, pal.ink, Semi)
                        T(
                            if (current) "正在使用 · ${s.book.rows.size} 笔"
                            else "创建于 " + info.created.take(10),
                            13,
                            pal.muted,
                        )
                    }
                    IconTap("Pencil", "重命名账本", ink = pal.tint, size = 19) {
                        s.prompt("重命名账本", info.name) { s.switchBook(info.id, it) }
                    }
                }
            }
            Gap(9)
        }
        CTA("＋  新建账本", secondary = true) {
            s.prompt("新建账本", hint = "账本名称") { s.switchBook(null, it) }
        }
        Hint("各账本的流水、账户、预算、自动备份和音效设置独立保存。新账本从零开始。")
    }
}

@Composable
fun OverviewScreen() {
    val b = bk
    val s = rz
    var mode by rememberPage("section") { mutableIntStateOf(0) }
    val sections = listOf("概览", "分类", "按月", "账户")
    val grouping =
        remember(mode, b) {
            when (mode) {
                1 ->
                    b.rows
                        .groupBy { it.category.ifBlank { it.type } }
                        .entries
                        .sortedByDescending { it.value.size }
                        .map { it.key to it.value }
                2 -> b.months.toSortedMap(reverseOrder()).toList()
                3 ->
                    b.accountRows.entries.map { it.key to it.value } +
                        listOf("未指定账户" to b.rows.filter { it.from.isBlank() })
                else -> b.rows.groupBy { it.type }.toList()
            }
        }
    Column(Modifier.fillMaxSize()) {
        SheetHeader("账本概览")
        Segments(sections, mode, Modifier.padding(horizontal = 18.dp).fillMaxWidth()) { mode = it }
        key(mode) {
            LazyColumn(
                Modifier.weight(1f),
                contentPadding = PaddingValues(18.dp),
                verticalArrangement = Arrangement.spacedBy(10.dp),
            ) {
                if (mode == 0)
                    item {
                        val total = remember(b) { b.rows.sumBills() }
                        CardBox {
                            Option("记账天数", "${b.days.size} 天")
                            Option("流水", "${b.rows.size} 笔") {
                                s.open("list", item = ListFilter("全部账单"))
                            }
                            MoneyOption("总支出", money(total.expense, b.hidden))
                            MoneyOption("总收入", money(total.income, b.hidden))
                            MoneyOption("净收支", money(total.net, b.hidden))
                        }
                    }
                items(grouping) { (k, list) ->
                    val title = if (mode == 3) b.accountName(k) else k
                    CardBox(
                        Modifier.hit {
                            s.showList(
                                title,
                                list,
                                if (mode == 1) k else "",
                                list.firstOrNull()?.kind == "收入",
                            )
                        }
                    ) {
                        Option(title, "${list.size} 笔")
                        if (mode == 2) {
                            val sum = remember(list) { list.sumBills() }
                            Row(Modifier.padding(horizontal = 16.dp).padding(bottom = 12.dp)) {
                                Amount(sum.expense, 16, pal.expense, Modifier.weight(1f))
                                Amount(
                                    sum.income,
                                    16,
                                    pal.income,
                                    Modifier.weight(1f),
                                    TextAlign.End,
                                )
                            }
                        }
                    }
                }
            }
        }
    }
}
