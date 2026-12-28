package app.shizhang.pocketledger

import android.Manifest
import android.content.pm.PackageManager
import android.os.Build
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
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.*
import androidx.compose.ui.layout.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.input.*
import androidx.compose.ui.text.style.*
import androidx.compose.ui.unit.*
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*

@Composable
fun AccountEditor(existing: String) {
    val s = rz
    val b = bk
    val editing = existing.isNotEmpty()
    val page = LocalRoute.current
    val density = LocalDensity.current.density
    val fullMotion = motion.full
    var preview by remember { mutableStateOf<LayoutCoordinates?>(null) }
    val old = b.wallet.dict(existing)
    val protectAmount = b.hidden && editing && b.balance(existing) != null
    val protectLimit = b.hidden && editing && old.has("creditLimit")
    var title by rememberPage("title") { mutableStateOf(b.accountName(existing)) }
    var kind by
        rememberPage("kind") { mutableIntStateOf(if (editing) b.accountType(existing) else 0) }
    var amount by
        rememberPage("amount") {
            mutableStateOf(
                b.balance(existing)
                    ?.takeUnless { protectAmount }
                    ?.let { decimal(if (b.isCredit(existing)) -it else it) }
                    .orEmpty()
            )
        }
    var spec by rememberPage("spec") { mutableStateOf(old) }
    var issuer by rememberPage("issuer") { mutableStateOf(old.str("issuer")) }
    var limit by
        rememberPage("limit") {
            mutableStateOf(
                old.long("creditLimit").takeIf { !protectLimit && it > 0 }?.let(::decimal).orEmpty()
            )
        }
    var closeDay by
        rememberPage("closeDay") {
            mutableIntStateOf(old.dict("statement").optInt("day", 1).coerceIn(1, 31))
        }
    var dueDay by
        rememberPage("dueDay") {
            mutableIntStateOf(old.dict("statement").optInt("dueDay", 20).coerceIn(1, 31))
        }
    val rule = old.dict("statement")
    var cycle by rememberPage("cycle") { mutableStateOf(!editing || rule.flag("automatic")) }
    var due by rememberPage("due") { mutableStateOf(rule.str("due")) }
    var manual by rememberPage("manual") { mutableStateOf("") }
    val priorBill = remember(b, existing) { b.cycles(existing).firstOrNull { it.remaining > 0L } }
    var moreTypes by rememberPage("moreTypes") { mutableStateOf(kind >= 5) }
    var notify by rememberPage("notify") { mutableStateOf(old.dict("statement").flag("notify")) }
    val callback =
        s.stack.firstOrNull { it.name == "account" && it.key == existing }?.item as? AccountCreated
    val context = LocalContext.current
    val grant =
        rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) { yes ->
            notify = yes
            if (!yes) s.say("通知未获授权，仍可以在钱包查看还款日")
        }
    val credit = kind == 2 || kind == 4
    val value =
        if (protectAmount) b.balance(existing)
        else if (amount.isBlank()) null
        else
            parseCents(amount.removePrefix("-"))?.let {
                if (credit && !amount.startsWith("-")) -it else it
            }
    fun current() =
        spec.patched(
            "type" to kind,
            "issuer" to issuer.ifBlank { title.trim() },
            "paint" to spec.optInt("paint", kind % 8),
        )
    fun cover() {
        s.open("covers", item = CoverPick(existing, title, current(), value) { spec = it })
    }
    fun save() {
        if (title.isBlank()) {
            s.say("请先填写账户名称")
            return
        }
        if (amount.isNotBlank() && (value == null || !credit && amount.startsWith("-"))) {
            s.say("请核对实际余额")
            return
        }
        if (limit.isNotBlank() && credit && parseCents(limit) == null) {
            s.say("请核对信用额度")
            return
        }
        var complete =
            current()
                .patched(
                    "creditLimit" to if (credit && limit.isNotBlank()) parseCents(limit) else null
                )
        if (credit && cycle) {
            if (
                editing &&
                    rule.flag("automatic") &&
                    priorBill != null &&
                    rule.optInt("day") != closeDay
            ) {
                s.say("请先结清现有账期，再更改账单日")
                return
            }
            if (!rule.flag("automatic") && priorBill != null) {
                s.say("请先结清手动账单")
                return
            }
            val cutover = !rule.flag("automatic") && editing
            val since =
                if (cutover) today() else rule.str("automaticSince").ifBlank { "1900-01-01" }
            val priorRows =
                if (cutover)
                    b.accountRows[existing]
                        .orEmpty()
                        .filter { it.day == since }
                        .map { it.id }
                        .array()
                else rule.opt("priorDayRows")
            complete =
                complete.patched(
                    "statement" to
                        rule.patched(
                            "day" to closeDay,
                            "dueDay" to dueDay,
                            "automatic" to true,
                            "notify" to notify,
                            "automaticSince" to since,
                            "priorDayRows" to priorRows,
                        )
                )
        } else if (credit) {
            if (rule.flag("automatic") && priorBill != null) {
                s.say("请先结清自动账期")
                return
            }
            val n = parseCents(manual)
            if (manual.isNotEmpty() && (n == null || due.isEmpty())) {
                s.say("请填写有效还款日和应还金额")
                return
            }
            val existingBill = if (rule.flag("automatic")) json() else rule
            val base =
                existingBill.patched(
                    "day" to closeDay,
                    "due" to due.takeIf { it.isNotEmpty() },
                    "notify" to notify,
                    "automatic" to false,
                )
            if (n != null) {
                base.put("amount", n).put("since", today()).put("id", uuid())
            }
            if (notify && (!base.has("amount") || due.isEmpty())) {
                s.say("请先填写还款日及本期应还")
                return
            }
            complete = complete.patched("statement" to base)
        } else complete = complete.patched("statement" to null)
        val name = title.trim()
        val key = existing.ifEmpty { b.freshAccountKey(name) }
        val arrival = if (editing || !fullMotion || callback != null || s.tab != 4) null
        else preview?.takeIf { it.isAttached }?.let {
            val pos = it.positionInRoot() / density
            val size = Size(it.size.width / density, it.size.height / density)
            WalletArrival(key, Rect(pos, size), page, b.cards)
        }
        s.change(
            if (editing) "账户已保存" else "",
            back = true,
            after = {
                if (!editing) {
                    if (s.tab == 4 && callback == null) {
                        s.newCard = key
                        s.arrival = arrival
                    }
                    callback?.apply?.invoke(key)
                }
                Reminder.schedule(context, s.book)
            },
        ) {
            saveAccount(existing.ifEmpty { null }, name, complete, value)
        }
    }
    SheetPage(if (editing) "编辑账户" else "新建账户", "保存", { save() }) {
        CardBox {
            Row(Modifier.padding(12.dp), verticalAlignment = Alignment.CenterVertically) {
                Box(
                    Modifier.weight(.36f).aspectRatio(PassRatio).onGloballyPositioned { preview = it }
                        .graphicsLayer { alpha = if (s.arrival?.page === page) 0f else 1f }
                        .clip(round(12)).hit("预览与选择卡面") {
                        cover()
                    }
                ) {
                    Pass(existing.ifEmpty { title }, Modifier.fillMaxWidth(), mini = true,
                        outerShadow = true, spec = current(), caption = title.ifBlank { issuer }, funds = value)
                }
                Space(12)
                Column(Modifier.weight(.64f)) {
                    Field(title, "账户名称") { title = it.take(40) }
                    Toggle("自动配色", !spec.flag("manual")) { spec = spec.patched("manual" to !it) }
                }
            }
            Line()
            Option(
                "卡面 DIY",
                if (spec.str("cardArtwork").isNotBlank()) "我的照片" else "内置卡面与相册",
                "Palette",
            ) {
                cover()
            }
            Line()
            Option("卡片币种", spec.str("displayCurrency", BASE), "CircleDollarSign") {
                s.pickCurrency(spec.str("displayCurrency", BASE)) {
                    spec = spec.patched("displayCurrency" to it)
                }
            }
        }
        Hint("卡片币种只改变卡面显示。交易汇率请在记账时设置。")
        Section(if (credit) "总待还（元）" else "当前余额（元）")
        if (protectAmount) HiddenValue("余额")
        else Field(amount, "可以留空，稍后校准", number = true) { amount = it }
        if (credit) {
            Hint("填写实际待还，不填可用额度。已有溢缴款可在账户详情中校准。")
            if (protectLimit) HiddenValue("信用额度")
            else Field(limit, "信用额度（可选）", number = true) { limit = it }
            Gap()
            CardBox {
                Row(Modifier.padding(14.dp), verticalAlignment = Alignment.CenterVertically) {
                    T("账期方式", 16)
                    Space(18)
                    Segments(listOf("自动", "手动"), if (cycle) 0 else 1, Modifier.weight(1f)) { i ->
                        val next = i == 0
                        if (next != cycle) {
                            if (priorBill != null && next != rule.flag("automatic"))
                                s.say("请先结清现有账期")
                            else if (editing && rule.length() > 0)
                                s.ask("切换账期方式？", "保存后旧流水保留，自动账期从切换日开始。", "切换") { cycle = next }
                            else cycle = next
                        }
                    }
                }
                if (cycle) {
                    val days = (1..31).map { it.toString() }
                    Line()
                    Option("账单日", "每月 ${closeDay} 日") {
                        s.choose(
                            Choice("账单日", days, closeDay.toString(), show = { "每月 $it 日" }) {
                                closeDay = it.toInt()
                            }
                        )
                    }
                    Line()
                    Option("还款日", "每月 ${dueDay} 日") {
                        s.choose(
                            Choice("还款日", days, dueDay.toString(), show = { "每月 $it 日" }) {
                                dueDay = it.toInt()
                            }
                        )
                    }
                } else {
                    MoneyOption(
                        "本期剩余应还",
                        if (manual.isNotEmpty()) manual
                        else if (rule.has("amount")) money(priorBill?.remaining ?: 0, b.hidden)
                        else "待填写",
                    ) {
                        if (b.hidden && rule.has("amount")) s.say("请先显示金额")
                        else
                            s.prompt(
                                "本期剩余应还（元）",
                                manual.ifBlank { priorBill?.remaining?.let(::decimal).orEmpty() },
                                numeric = true,
                            ) { v ->
                                if (parseCents(v) != null) manual = v else s.say("请核对本期金额")
                            }
                    }
                    Line()
                    Option("本期还款日", due.ifBlank { "未设置" }) {
                        s.chooseDay(
                            runCatching { LocalDate.parse(due) }.getOrDefault(LocalDate.now())
                        ) {
                            due = it.toString()
                        }
                    }
                }
                run {
                    Line()
                    Toggle("还款提醒", notify, "提前三天和当天提醒，不发起扣款") {
                        if (
                            it &&
                                Build.VERSION.SDK_INT >= 33 &&
                                context.checkSelfPermission(
                                    Manifest.permission.POST_NOTIFICATIONS
                                ) != PackageManager.PERMISSION_GRANTED
                        )
                            grant.launch(Manifest.permission.POST_NOTIFICATIONS)
                        else notify = it
                    }
                }
            }
            if (cycle) Hint("按有记录的消费计算账期，初始待还不重复计入。遇短月按月底处理。")
        } else Hint("录入当前实际余额，已有流水保留。")
        Section("账户类型", if (moreTypes) "收起" else "更多类型") { moreTypes = !moreTypes }
        for (line in (0..if (moreTypes || kind >= 5) 10 else 4).chunked(3)) {
            Row(horizontalArrangement = Arrangement.spacedBy(7.dp)) {
                for (k in line) Box(
                    Modifier.weight(1f)
                        .height(44.dp)
                        .background(if (kind == k) pal.soft else pal.paper, round(14))
                        .clip(round(14))
                        .hit {
                            val nextCredit = k == 2 || k == 4
                            if (
                                (protectAmount || protectLimit || priorBill != null) &&
                                    credit != nextCredit
                            )
                                s.say("请先显示金额并核对未结账期")
                            else if (kind != k) {
                                if (credit != nextCredit) amount = ""
                                kind = k
                                issuer = ""
                            }
                        },
                    contentAlignment = Alignment.Center,
                ) {
                    FitLabel(s.typeName(k), 14, if (kind == k) pal.tint else pal.ink, Medium)
                }
                repeat(3 - line.size) { Spacer(Modifier.weight(1f)) }
            }
            Gap(7)
        }
        val bank = kind in listOf(1, 2, 5)
        val brands =
            if (bank) s.library.strings("bankNames")
            else
                s.library
                    .getJSONArray("accountTypes")
                    .getJSONArray(kind)
                    .optJSONArray(3)
                    ?.let { l -> List(l.length()) { l.getString(it) } }
                    .orEmpty()
        if (brands.isNotEmpty()) {
            Section(if (bank) "所属银行" else "平台")
            for (line in brands.chunked(4)) {
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    for (v in line) Column(
                        Modifier.weight(1f)
                            .height(66.dp)
                            .clip(round(14))
                            .background(if (issuer == v) pal.soft else pal.paper)
                            .hit {
                                issuer = v
                                if (title.isBlank()) title = v + if (kind == 2) "信用卡" else ""
                            },
                        horizontalAlignment = Alignment.CenterHorizontally,
                        verticalArrangement = Arrangement.Center,
                    ) {
                        Tile(v, 27)
                        Gap(4)
                        FitLabel(
                            v,
                            12,
                            if (v == issuer) pal.tint else pal.ink,
                            Medium,
                            Modifier.padding(horizontal = 3.dp),
                        )
                    }
                    repeat(4 - line.size) { Spacer(Modifier.weight(1f)) }
                }
                Gap(6)
            }
        }
        Gap(18)
        CTA("保存账户") { save() }
    }
}

@Composable
private fun HiddenValue(label: String) {
    val s = rz
    CardBox(radius = 14) { Option(label, "金额已隐藏", "EyeOff") { s.say("请先在钱包显示金额，再编辑已有数值") } }
}

@Composable
fun CoverScreen(pick: CoverPick) {
    val s = rz
    val images = s.library.objects("cardDesigns")
    var personal by rememberPage("gallery") { mutableStateOf(isId(pick.spec.str("cardArtwork"))) }
    val photos =
        rememberPage("photos") {
            mutableStateListOf<String>().apply {
                addAll(
                    (listOf(pick.spec.str("cardArtwork")) +
                            s.book.cards.map { s.book.wallet.dict(it).str("cardArtwork") })
                        .filter(::isId)
                        .distinct()
                )
            }
        }
    var spec by rememberPage("spec") { mutableStateOf(pick.spec) }
    val context = LocalContext.current
    val picker =
        rememberLauncherForActivityResult(ActivityResultContracts.GetContent()) { uri ->
            if (uri != null)
                s.runJob({ s.files.storePhoto(compressPicture(context, uri)) }) { key ->
                    photos.add(0, key)
                    personal = true
                    spec = spec.patched("cardArtwork" to key, "cardDesign" to null)
                }
        }
    SheetPage(
        "卡面 DIY",
        "使用",
        {
            s.pop()
            pick.apply(spec)
        },
    ) {
        Pass(
            pick.key,
            Modifier.fillMaxWidth(),
            spec = spec,
            caption = pick.title,
            funds = pick.amount,
        )
        Gap()
        CardBox {
            Option("从相册选图", "仅保存到本机", "ImagePlus") { picker.launch("image/*") }
            Line()
            Option("使用默认外观", icon = "RotateCcw") {
                spec =
                    spec.patched(
                        "cardArtwork" to null,
                        "cardDesign" to null,
                        "manual" to false,
                        "paint" to spec.optInt("type"),
                    )
            }
        }
        Gap()
        Section("卡片样式")
        Row(
            Modifier.horizontalScroll(rememberScrollState()),
            horizontalArrangement = Arrangement.spacedBy(9.dp),
        ) {
            for (i in 0..7) ArtPicture(
                "card-$i.png",
                Modifier.size(105.dp, 66.dp).clip(round(11)).hit {
                    spec =
                        spec.patched(
                            "cardArtwork" to null,
                            "cardDesign" to null,
                            "manual" to true,
                            "paint" to i,
                        )
                },
            )
        }
        Gap()
        Segments(
            listOf("鸣潮  ${images.size}", "我的照片"),
            if (personal) 1 else 0,
            Modifier.fillMaxWidth(),
        ) {
            personal = it == 1
        }
        Gap()
        BoxWithConstraints(Modifier.fillMaxWidth()) {
            val cols = if (maxWidth < 314.dp) 2 else 3
            val entries =
                if (personal) photos.map { it to it }
                else images.map { it.str("id") to it.str("thumb") }
            Column {
                if (entries.isEmpty()) CTA("从相册选择卡面", secondary = true) { picker.launch("image/*") }
                for (line in entries.chunked(cols)) {
                    Row(horizontalArrangement = Arrangement.spacedBy(9.dp)) {
                        for ((id, file) in line) {
                            val selected =
                                spec.str(if (personal) "cardArtwork" else "cardDesign") == id
                            Box(
                                Modifier.weight(1f)
                                    .aspectRatio(PassRatio)
                                    .clip(round(12))
                                    .then(
                                        if (selected) Modifier.border(2.5.dp, pal.tint, round(12))
                                        else Modifier
                                    )
                                    .hit("选择卡面") {
                                        spec =
                                            spec.patched(
                                                "cardDesign" to id.takeUnless { personal },
                                                "cardArtwork" to id.takeIf { personal },
                                            )
                                    }
                            ) {
                                ArtPicture(file, Modifier.fillMaxSize(), personal)
                                if (selected)
                                    Glyph(
                                        "CircleCheck",
                                        19,
                                        pal.tint,
                                        Modifier.align(Alignment.TopEnd)
                                            .padding(5.dp)
                                            .background(pal.paper, CircleShape),
                                    )
                            }
                        }
                        repeat(cols - line.size) { Spacer(Modifier.weight(1f)) }
                    }
                    Gap(9)
                }
            }
        }
    }
}

fun RzState.removeAccount(key: String) {
    ask("移出「${book.accountName(key)}」？", "历史流水会保留，可以在设置中恢复账户。", "移出", true) {
        change(
            "账户已移出",
            undoable = true,
            back = stack.lastOrNull()?.name in listOf("accountInfo", "cardPrefs"),
            after = {
                if (stack.lastOrNull()?.name == "accountInfo" && stack.lastOrNull()?.key == key)
                    pop()
                sounds.play(3, book)
            },
        ) {
            setRemoved(key, true)
        }
    }
}

@Composable
fun AccountDetail(key: String) {
    val s = rz
    val b = bk
    val rows = b.accountRows[key].orEmpty()
    val value = b.balance(key)
    val credit = b.isCredit(key)
    val cycles = remember(b, key) { b.cycles(key) }
    val due = cycles.filter { it.end <= LocalDate.now() }.sumOf { it.remaining }
    fun calibrate() {
        s.open("reconcile", key)
    }
    val page = LocalRoute.current
    val flight = page.item as? WalletFlight
    SheetPage(
        b.accountName(key),
        "编辑",
        { s.open("account", key) },
        scroll = flight?.scroll ?: rememberScrollState(),
    ) {
        val flying = flight != null && motion.full
        Pass(
            key,
            Modifier.fillMaxWidth()
                .graphicsLayer { alpha = if (flying && page.progress < 1f) 0f else 1f }
                .hit("返回全部账户") { s.pop() },
        )
        Gap()
        Row(horizontalArrangement = Arrangement.spacedBy(9.dp)) {
            CTA(if (credit) "记还款" else "转账", Modifier.weight(1f)) {
                val payer = b.accounts.firstOrNull { it != key && !b.isCredit(it) }.orEmpty()
                val row =
                    if (credit)
                        Bill(
                            type = "还款",
                            category = "",
                            from = payer,
                            to = key,
                            amount = if (!b.hidden) due else 0,
                        )
                    else
                        Bill(
                            type = "转账",
                            category = "",
                            from = key,
                            to = b.accounts.firstOrNull { it != key }.orEmpty(),
                        )
                s.entry(Draft(row))
            }
            CTA("余额校准", Modifier.weight(1f), secondary = true) { calibrate() }
        }
        Gap()
        CardBox {
            MoneyOption(
                if (credit) "待还金额" else "实际余额",
                value?.let { money(if (credit) -it else it, b.hidden) } ?: "未填写",
                "ChartSpline",
            ) {
                s.open("worth", key)
            }
            if (!credit && (b.held[key] ?: 0) > 0) {
                Line()
                MoneyOption("目标留存", money(b.held[key] ?: 0, b.hidden), "PiggyBank") {
                    s.open("goals")
                }
            }
            if (credit && b.wallet.dict(key).long("creditLimit") > 0) {
                Line()
                MoneyOption("信用额度", money(b.wallet.dict(key).long("creditLimit"), b.hidden))
            }
            Line()
            Toggle("计入净资产", key !in b.excluded) { enabled ->
                s.patch(
                    "worthExcluded" to (if (enabled) b.excluded - key else b.excluded + key).array(),
                    message = if (enabled) "已计入净资产" else "已从净资产中排除",
                )
            }
        }
        Gap()
        CardBox { Option("卡片设置", "显示与排序", "Settings") { s.open("cardPrefs", key) } }
        if (credit) {
            Gap()
            val limit = b.wallet.dict(key).long("creditLimit")
            val spend = maxOf(0L, -(value ?: 0L))
            CardBox {
                MoneyOption(
                    "账期与还款",
                    if (cycles.isEmpty()) "设置账期" else money(due, b.hidden),
                    "Calendar",
                ) {
                    s.open("credit", key)
                }
                if (limit > 0 && value != null) {
                    Line()
                    MoneyOption("剩余额度", money(limit - spend, b.hidden), "CreditCard")
                    if (!b.hidden) Column(Modifier.padding(16.dp)) { Progress(spend, limit) }
                }
            }
        }
        Gap()
        if (b.accountType(key) == 5) {
            Section("银行存款")
            Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                for (take in listOf(false, true)) CTA(
                    if (take) "取回存款" else "存入存款",
                    Modifier.weight(1f),
                    secondary = take,
                ) {
                    s.open("savingMove", item = SavingMove(deposit = key, take = take))
                }
            }
        }
        Section("最近流水", "全部 ${rows.size} 笔") {
            s.open("list", item = ListFilter(b.accountName(key), rows.map { it.id }.toSet()))
        }
        CardBox {
            if (rows.isEmpty()) Placeholder("还没有流水", icon = "ReceiptText")
            rows.take(12).forEach { BillRow(it) }
        }
        val adjustments = b.raw.objects("adjustments").filter { it.str("account") == key }
        if (adjustments.isNotEmpty()) {
            Gap()
            Section("校准记录")
            CardBox {
                adjustments.take(15).forEach {
                    MoneyOption(it.str("date").take(10), money(it.long("delta"), b.hidden))
                }
            }
        }
        Gap(22)
        CTA("移出钱包", danger = true, secondary = true) { s.removeAccount(key) }
    }
}

@Composable
fun AccountManager() {
    val s = rz
    val b = bk
    var order by remember(b) { mutableStateOf(b.accounts) }
    var dragged by rememberPage("dragged") { mutableStateOf<String?>(null) }
    var distance by rememberPage("distance") { mutableFloatStateOf(0f) }
    fun swap(from: Int, to: Int) {
        if (from !in order.indices || to !in order.indices) return
        val items = order.toMutableList()
        items.add(to, items.removeAt(from))
        order = items
    }
    fun saveOrder() {
        if (order != b.accounts)
            s.patch("cardOrder" to (order + b.removed).array(), message = "排序已保存")
        dragged = null
        distance = 0f
    }
    SheetPage("账户管理", "新建", { s.open("account") }) {
        Hint("长按左侧手柄上下拖动排序。隐藏只影响卡片显示，点账户可以编辑。")
        if (order.isEmpty())
            Placeholder("还没有账户", icon = "Wallet", action = "新建账户") { s.open("account") }
        else
            CardBox {
                for (key in order) key(key) {
                    val selected = dragged == key
                    Row(
                        Modifier.fillMaxWidth()
                            .height(68.dp)
                            .zIndex(if (selected) 2f else 0f)
                            .graphicsLayer { translationY = if (selected) distance else 0f }
                            .background(if (selected) pal.soft else pal.paper),
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        Box(
                            Modifier.width(44.dp).fillMaxHeight().pointerInput(key) {
                                detectDragGesturesAfterLongPress(
                                    onDragStart = {
                                        dragged = key
                                        distance = 0f
                                    },
                                    onDragCancel = {
                                        order = b.accounts
                                        dragged = null
                                    },
                                    onDragEnd = { saveOrder() },
                                ) { change, delta ->
                                    change.consume()
                                    distance += delta.y
                                    val i = order.indexOf(key)
                                    val step = 68.dp.toPx()
                                    if (distance > step / 2 && i < order.lastIndex) {
                                        swap(i, i + 1)
                                        distance -= step
                                    } else if (distance < -step / 2 && i > 0) {
                                        swap(i, i - 1)
                                        distance += step
                                    }
                                }
                            },
                            contentAlignment = Alignment.Center,
                        ) {
                            Glyph("GripVertical", 20, pal.muted)
                        }
                        Tile(s.badge(key), 34)
                        Space(9)
                        Column(Modifier.weight(1f).hit { s.open("cardPrefs", key) }) {
                            T(b.accountName(key), 16, pal.ink, Semi)
                            T(
                                listOfNotNull(
                                        if (key in b.hiddenCards) "已隐藏" else "显示中",
                                        if (key in b.excluded) "不计净资产" else null,
                                        if (key == b.defaultAccount) "默认" else null,
                                    )
                                    .joinToString(" · "),
                                13,
                                pal.muted,
                            )
                        }
                        IconTap(
                            if (key in b.hiddenCards) "EyeOff" else "Eye",
                            "切换账户显示",
                            ink = pal.muted,
                            size = 18,
                        ) {
                            s.patch(
                                "hiddenCards" to
                                    (if (key in b.hiddenCards) b.hiddenCards - key
                                        else b.hiddenCards + key)
                                        .array(),
                                message = if (key in b.hiddenCards) "卡片已显示" else "卡片已隐藏",
                            )
                        }
                        IconTap("Trash2", "移出账户", ink = pal.red, size = 17) { s.removeAccount(key) }
                    }
                }
            }
        Gap()
        CardBox {
            Option("默认账户", b.accountName(b.defaultAccount).ifEmpty { "最近使用" }, "Wallet") {
                s.choose(
                    Choice(
                        "默认账户",
                        listOf("") + b.accounts,
                        b.defaultAccount,
                        show = { b.accountName(it).ifEmpty { "最近使用" } },
                    ) {
                        s.patch("account" to it, message = "默认账户已更新")
                    }
                )
            }
        }
    }
}
