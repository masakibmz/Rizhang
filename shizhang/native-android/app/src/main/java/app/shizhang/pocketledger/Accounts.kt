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
    var cycle by rememberPage("cycle") { mutableStateOf(old.dict("statement").flag("automatic")) }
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
            val rule = old.dict("statement")
            complete =
                complete.patched(
                    "statement" to
                        rule.patched(
                            "day" to closeDay,
                            "dueDay" to dueDay,
                            "automatic" to true,
                            "notify" to notify,
                            "automaticSince" to
                                rule.str("automaticSince").ifEmpty {
                                    if (editing) today() else "1900-01-01"
                                },
                        )
                )
        } else if (old.dict("statement").flag("automatic") || !credit)
            complete = complete.patched("statement" to null)
        val name = title.trim()
        s.change(
            "账户已保存",
            back = true,
            after = {
                if (!editing) callback?.apply?.invoke(name)
                Reminder.schedule(context, s.book)
            },
        ) {
            saveAccount(existing.ifEmpty { null }, name, complete, value)
        }
    }
    SheetPage(if (editing) "编辑账户" else "新建账户", "保存", { save() }) {
        Box(Modifier.fillMaxWidth(), contentAlignment = Alignment.Center) {
            Pass(
                existing,
                Modifier.fillMaxWidth(.70f).hit("卡面 DIY") { cover() },
                spec = current(),
                caption = title.ifBlank { s.typeName(kind) },
                funds = value,
            )
        }
        Gap(9)
        T(
            "卡面 DIY",
            15,
            pal.tint,
            Semi,
            Modifier.fillMaxWidth().hit { cover() }.padding(9.dp),
            TextAlign.Center,
        )
        Gap(10)
        CardBox {
            Option("账户类型", s.typeName(kind), "Wallet") {
                s.choose(
                    Choice(
                        "账户类型",
                        (0..10).map { it.toString() },
                        kind.toString(),
                        show = { s.typeName(it.toInt()) },
                    ) {
                        val was = kind == 2 || kind == 4
                        if ((protectAmount || protectLimit) && was != (it == "2" || it == "4")) {
                            s.say("请先显示金额，再切换资产和信用账户")
                            return@Choice
                        }
                        kind = it.toInt()
                        issuer = ""
                        if (was != (kind == 2 || kind == 4)) amount = ""
                    }
                )
            }
            Line()
            val brands =
                if (kind == 1 || kind == 2) s.library.strings("bankNames")
                else
                    s.library
                        .getJSONArray("accountTypes")
                        .getJSONArray(kind.coerceIn(0, 10))
                        .optJSONArray(3)
                        ?.let { a -> List(a.length()) { a.getString(it) } }
                        .orEmpty()
            if (brands.isNotEmpty()) {
                Option(if (kind in 1..2) "发卡银行" else "平台", issuer.ifBlank { "自行填写" }, "Landmark") {
                    s.choose(
                        Choice("选择机构", brands + "其他", issuer, mark = { it }) { v ->
                            issuer = if (v == "其他") "" else v
                            if (title.isBlank() && issuer.isNotBlank())
                                title = issuer + if (kind == 2) "信用卡" else ""
                        }
                    )
                }
                Line()
            }
            Field(title, "账户名称", Modifier.padding(12.dp)) { title = it.take(40) }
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
                Toggle("自动账期", cycle, "账单日当日的消费计入本期") { cycle = it }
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
    var spec by rememberPage("spec") { mutableStateOf(pick.spec) }
    val context = LocalContext.current
    val picker =
        rememberLauncherForActivityResult(ActivityResultContracts.GetContent()) { uri ->
            if (uri != null)
                s.runJob({ s.files.storePhoto(compressPicture(context, uri)) }) { key ->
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
        Section("鸣潮", "${images.size} 张")
        for (line in images.chunked(3)) {
            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                for (image in line) {
                    val id = image.str("id")
                    val selected = spec.str("cardDesign") == id
                    ArtPicture(
                        image.str("thumb"),
                        Modifier.weight(1f)
                            .aspectRatio(1.605f)
                            .clip(round(12))
                            .then(
                                if (selected) Modifier.border(3.dp, pal.tint, round(12))
                                else Modifier
                            )
                            .hit("选择卡面 $id") {
                                spec = spec.patched("cardDesign" to id, "cardArtwork" to null)
                            },
                    )
                }
                repeat(3 - line.size) { Spacer(Modifier.weight(1f)) }
            }
            Gap(8)
        }
    }
}

fun RzState.removeAccount(key: String) {
    ask("移出「${book.accountName(key)}」？", "历史流水会保留，可以在设置中恢复账户。", "移出", true) {
        change(
            "账户已移出",
            back = stack.lastOrNull()?.name == "accountInfo",
            after = { sounds.play(3, book) },
        ) {
            setRemoved(key, true)
        }
    }
}

@Composable
fun AccountDetail(key: String) {
    val s = rz
    val b = bk
    val rows = remember(b, key) { b.rows.filter { it.from == key || it.to == key } }
    val value = b.balance(key)
    val credit = b.isCredit(key)
    val cycles = remember(b, key) { b.cycles(key) }
    val due = cycles.filter { it.end <= LocalDate.now() }.sumOf { it.remaining }
    fun calibrate() {
        s.prompt(
            if (credit) "实际待还（元）" else "实际余额（元）",
            if (b.hidden) "" else value?.let { decimal(if (credit) -it else it) }.orEmpty(),
            "按当前实际金额校准",
            true,
        ) { raw ->
            val amount = parseCents(raw.removePrefix("-"))
            if (amount == null || !credit && raw.startsWith("-")) s.say("请输入正确金额")
            else
                s.change("已校准，不计入收支") {
                    calibrate(key, if (credit && !raw.startsWith("-")) -amount else amount)
                }
        }
    }
    SheetPage(b.accountName(key), "编辑", { s.open("account", key) }) {
        Pass(key, Modifier.fillMaxWidth())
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
                    "worthExcluded" to (if (enabled) b.excluded - key else b.excluded + key).array()
                )
            }
        }
        if (credit) {
            Gap()
            Section("信用账期", "管理") { s.open("account", key) }
            CardBox {
                if (cycles.isEmpty()) Option("本期待还", "暂无已记账期")
                cycles.asReversed().take(12).forEachIndexed { i, c ->
                    if (i > 0) Line()
                    MoneyOption(
                        if (c.end > LocalDate.now()) "未出账" else "${c.due} 到期",
                        if (c.remaining == 0L) "已结清" else money(c.remaining, b.hidden),
                    ) {
                        s.ask(
                            "${c.end} 账期",
                            "账单金额 ${money(c.amount,b.hidden)}\n已还 ${money(c.paid,b.hidden)}\n剩余 ${money(c.remaining,b.hidden)}",
                            "记还款",
                        ) {
                            s.entry(
                                Draft(
                                    Bill(
                                        type = "还款",
                                        category = "",
                                        to = key,
                                        from =
                                            b.accounts
                                                .firstOrNull { it != key && !b.isCredit(it) }
                                                .orEmpty(),
                                        amount = if (b.hidden) 0 else c.remaining,
                                        data = json("statementID" to "auto:${c.end}"),
                                    )
                                )
                            )
                        }
                    }
                }
            }
        }
        Gap()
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
                        Column(Modifier.weight(1f).hit { s.open("account", key) }) {
                            T(b.accountName(key), 16, pal.ink, Semi)
                            AmountText(
                                b.funds(key)?.let { money(it, b.hidden) } ?: "未填写",
                                13,
                                pal.muted,
                                Medium,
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
                                        .array()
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
                        s.patch("account" to it)
                    }
                )
            }
        }
    }
}
