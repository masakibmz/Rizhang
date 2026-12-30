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
import androidx.compose.ui.focus.onFocusChanged
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.*
import androidx.compose.ui.platform.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.input.*
import androidx.compose.ui.text.style.*
import androidx.compose.ui.unit.*
import java.time.*
import java.util.Locale
import kotlin.math.*
import kotlinx.coroutines.*
import org.json.JSONObject

val units =
    listOf(
        "CNY",
        "USD",
        "HKD",
        "EUR",
        "JPY",
        "GBP",
        "TWD",
        "MOP",
        "SGD",
        "AUD",
        "CAD",
        "KRW",
        "THB",
        "MYR",
        "CHF",
        "NZD",
    )
val unitNames =
    mapOf(
        "CNY" to "人民币",
        "USD" to "美元",
        "HKD" to "港币",
        "EUR" to "欧元",
        "JPY" to "日元",
        "GBP" to "英镑",
        "TWD" to "新台币",
        "MOP" to "澳门元",
        "SGD" to "新加坡元",
        "AUD" to "澳元",
        "CAD" to "加元",
        "KRW" to "韩元",
        "THB" to "泰铢",
        "MYR" to "林吉特",
        "CHF" to "瑞士法郎",
        "NZD" to "新西兰元",
    )

fun showUnit(code: String) =
    code +
        "  " +
        (unitNames[code]
            ?: runCatching { java.util.Currency.getInstance(code).getDisplayName(Locale.CHINA) }
                .getOrDefault(code))

fun RzState.pickCurrency(unit: String, selected: (String) -> Unit) {
    val codes =
        (units + java.util.Currency.getAvailableCurrencies().map { it.currencyCode }.sorted())
            .distinct()
            .filter { it != "XXX" && it != "XTS" }
    choose(Choice("选择币种", codes, unit, show = ::showUnit, pick = selected))
}

fun RzState.chooseAccount(
    selected: String,
    optional: Boolean = true,
    exclude: String = "",
    title: String = "选择账户",
    preferred: List<String>? = null,
    done: (String) -> Unit,
) {
    val all = (preferred ?: book.accounts).filter { it != exclude }
    val add = "＋ 新建账户"
    choose(
        Choice(
            title,
            (if (optional) listOf("") else emptyList()) + all + add,
            selected,
            show = { if (it == add) add else if (it == "") "未指定账户" else book.accountName(it) },
            amount = {
                if (it in all) book.funds(it)?.let { v -> money(v, book.hidden) }.orEmpty() else ""
            },
            mark = { if (it in all) book.wallet.dict(it).str("issuer").ifEmpty { it } else "" },
        ) {
            if (it == add) open("account", item = AccountCreated(done)) else done(it)
        }
    )
}

data class AccountCreated(val apply: (String) -> Unit)

fun RzState.categoryOptions(kind: String, parent: String = "", all: Boolean = false): List<String> {
    val b = book
    val rows =
        b.rows.filter { it.kind == kind && !it.move && (parent.isEmpty() || it.category == parent) }
    val history =
        rows.map { if (parent.isEmpty()) it.category else it.sub }.filter { it.isNotEmpty() }
    val scope = if (parent.isEmpty()) kind else "$kind/$parent"
    val defaults =
        if (parent.isEmpty()) library.strings(kind)
        else if (parent == "游戏")
            library.strings("seededGames") +
                b.raw.strings("myGames") +
                library.dict("subs").strings(parent)
        else library.dict("subs").strings(standard(parent))
    val extras =
        if (parent.isEmpty()) b.raw.dict("extraCats").strings(kind)
        else b.raw.dict("extraItems").strings(scope)
    val frequent =
        if (b.raw.flag("fixedOrder")) emptyList()
        else
            history
                .groupingBy { it }
                .eachCount()
                .entries
                .sortedByDescending { it.value }
                .map { it.key }
    val prefs = b.raw.dict("categoryPrefs").dict(scope)
    return (frequent + defaults + extras + history).distinct().filter {
        it.isNotBlank() && (all || !prefs.dict(it).flag("removed"))
    }
}

data class CategoryPick(
    val kind: String,
    val parent: String,
    val selected: String,
    val apply: (String) -> Unit,
)

@Composable
fun CategorySelector(spec: CategoryPick, settings: Boolean = false) {
    val s = rz
    val b = bk
    val child = spec.parent.isNotEmpty()
    val scope = if (!child) spec.kind else "${spec.kind}/${spec.parent}"
    val field = if (child) "extraItems" else "extraCats"
    val extra = b.raw.dict(field).strings(scope)
    val options = s.categoryOptions(spec.kind, spec.parent, true)
    val prefs = b.raw.dict("categoryPrefs").dict(scope)
    var query by rememberPage("query") { mutableStateOf("") }
    var manage by rememberPage("manage") { mutableStateOf(settings && child) }
    val names =
        (if (child && !settings) listOf("") else emptyList()) +
            options.filter { key ->
                (manage || !prefs.dict(key).flag("removed")) &&
                    listOf(
                            key,
                            standard(key),
                            b.categoryName(spec.kind, spec.parent, key),
                            s.library.dict("keywords").str(key),
                        )
                        .any { it.contains(query, true) }
            }
    fun addCategory() {
        s.prompt(if (child) "新增二级分类" else "新增分类", hint = "分类名称") { v ->
            if (v.length !in 1..24 || v in options) s.say("请输入不重复的分类名")
            else
                s.change("已添加", back = !settings, after = { if (!settings) spec.apply(v) }) {
                    raw.patched(field to raw.dict(field).patched(scope to (extra + v).array()))
                }
        }
    }
    fun removeCategory(key: String) {
        if (key !in extra) return
        val next = prefs.patched(key to prefs.dict(key).patched("removed" to true))
        s.change("已移出分类", undoable = true) {
            raw.patched("categoryPrefs" to raw.dict("categoryPrefs").patched(scope to next))
        }
    }
    fun edit(key: String, rename: Boolean = false) {
        val name = b.categoryName(spec.kind, spec.parent, key)
        val hidden = prefs.dict(key).flag("removed")
        val actions =
            if (hidden) listOf("恢复分类")
            else listOf("重命名") + if (key in extra) listOf("移出分类") else emptyList()
        fun applyAction(v: String) {
            fun save(info: JSONObject) {
                s.patch(
                    "categoryPrefs" to
                        b.raw.dict("categoryPrefs").patched(scope to prefs.patched(key to info))
                )
            }
            if (v == "重命名")
                s.prompt("重命名分类", name) { new ->
                    if (
                        new.isBlank() ||
                            new.length > 24 ||
                            options.any {
                                it != key && b.categoryName(spec.kind, spec.parent, it) == new
                            }
                    )
                        s.say("名称无效或已存在")
                    else save(prefs.dict(key).patched("name" to new))
                }
            else if (hidden) save(prefs.dict(key).patched("removed" to false))
            else removeCategory(key)
        }
        if (rename) applyAction("重命名") else s.choose(Choice(name, actions, pick = ::applyAction))
    }
    Column(Modifier.fillMaxSize()) {
        SheetHeader(
            if (child) b.categoryName(spec.kind, "", spec.parent) else "${spec.kind}分类",
            if (settings && child) "" else if (manage) "完成" else "管理",
            if (settings && child) null else ({ manage = !manage }),
        )
        Field(query, "搜索分类或关键词", Modifier.padding(horizontal = 16.dp), icon = "Search") {
            query = it
        }
        Gap(12)
        BoxWithConstraints(
            Modifier.weight(1f)
                .padding(horizontal = Design.inset)
                .clip(round(22))
                .background(pal.paper)
        ) {
            val cols = if (maxWidth >= 368.dp) 5 else if (maxWidth >= 302.dp) 4 else 3
            LazyColumn(Modifier.fillMaxSize().padding(6.dp)) {
                if (!child && spec.kind == "收入")
                    itemsIndexed(names, key = { _, k -> k }) { i, k ->
                        if (i > 0) Line(60)
                        ManageChoice(
                            b.categoryName(spec.kind, "", k),
                            k,
                            k == spec.selected,
                            k in extra,
                            { edit(k, true) },
                            { removeCategory(k) },
                        ) {
                            if (manage) edit(k)
                            else {
                                if (!settings) s.pop()
                                spec.apply(k)
                            }
                        }
                    }
                else
                    items(names.chunked(cols)) { line ->
                        Row(Modifier.fillMaxWidth()) {
                            for (key in line) {
                                val selected = key == spec.selected
                                val removed = prefs.dict(key).flag("removed")
                                Column(
                                    Modifier.weight(1f)
                                        .height(94.dp)
                                        .clip(round(17))
                                        .then(
                                            if (selected)
                                                Modifier.border(
                                                    1.dp,
                                                    pal.tint.copy(.48f),
                                                    round(17),
                                                )
                                            else Modifier
                                        )
                                        .background(if (selected) pal.soft else Color.Transparent)
                                        .combinedClickable(
                                            onClick = {
                                                if (manage && key.isNotBlank()) edit(key)
                                                else {
                                                    if (!settings) s.pop()
                                                    spec.apply(key)
                                                }
                                            },
                                            onLongClick = { if (key.isNotBlank()) edit(key) },
                                        )
                                        .alpha(if (removed) .42f else 1f),
                                    verticalArrangement = Arrangement.Center,
                                    horizontalAlignment = Alignment.CenterHorizontally,
                                ) {
                                    if (key.isBlank()) Glyph("CircleX", 30, pal.muted)
                                    else Tile(key, 36, spec.parent)
                                    Gap(7)
                                    T(
                                        if (key.isBlank()) "无细项"
                                        else b.categoryName(spec.kind, spec.parent, key),
                                        13,
                                        if (selected) pal.tint else pal.ink,
                                        Medium,
                                    )
                                }
                            }
                            repeat(cols - line.size) { Spacer(Modifier.weight(1f)) }
                        }
                    }
                if (names.isEmpty()) item { Placeholder("未找到匹配分类", icon = "Search") }
            }
        }
        if (spec.parent == "游戏")
            CTA("＋ 添加游戏", secondary = true) {
                val library = s.library.strings("gameLibrary")
                s.choose(
                    Choice("游戏库", library, mark = { it }) { game ->
                        s.change(
                            "已添加游戏",
                            back = !settings,
                            after = { if (!settings) spec.apply(game) },
                        ) {
                            raw.patched(
                                "myGames" to (raw.strings("myGames") + game).distinct().array()
                            )
                        }
                    }
                )
            }
        T(
            if (child) "＋ 添加二级分类" else "＋ 添加分类",
            16,
            pal.tint,
            Semi,
            Modifier.fillMaxWidth().hit { addCategory() }.padding(18.dp),
            TextAlign.Center,
        )
    }
}

@Composable
fun EntryScreen() {
    LocalRoute.current.entryForm.EntryBody()
}

@Composable
private fun EntryForm.EntryBody() {
    val s = rz
    val b = bk
    val page = LocalRoute.current
    val focus = LocalFocusManager.current
    val maskedPrefill = b.hidden && replace && source.isEmpty()
    val scroll = rememberPage("entryScroll") { ScrollState(0) }
    var direction by remember { mutableIntStateOf(0) }
    var focused by remember { mutableStateOf(false) }
    val scope = rememberCoroutineScope()
    val types =
        when {
            row.ref.isNotEmpty() || row.type == "报销" -> listOf(row.type)
            source.isNotEmpty() || draft.row.type == "退款" -> listOf("支出", "收入", "退款")
            else -> kinds.take(4)
        }
    val categories = remember(b, row.kind) { s.categoryOptions(row.kind) }
    fun setCategory(key: String, sub: String) {
        row =
            row.copy(
                category = key,
                sub = sub,
                from =
                    if (picked || draft.edit || row.type == "退款") row.from
                    else b.suggested(row.kind, key, sub),
            )
    }
    fun selectSub() {
        focus.clearFocus()
        s.open(
            "categories",
            item = CategoryPick(row.kind, row.category, row.sub) { setCategory(row.category, it) },
        )
    }
    fun switch(type: String) {
        if (type == row.type) {
            return
        }
        focus.clearFocus()
        scope.launch { scroll.scrollTo(0) }
        direction = if (types.indexOf(type) > types.indexOf(row.type)) 1 else -1
        switchTo(type, b) { s.categoryOptions(it).firstOrNull().orEmpty() }
    }
    fun requestRate(unit: String) {
        if (unit != currency) clearSuggestion()
        val serial = ++request
        currency = unit
        quote = if (unit == BASE) null else b.rates.optJSONObject(unit)?.let { Rate.from(it) }
        if (unit == BASE) return
        quoteStatus = "获取汇率中"
        scope.launch {
            val result = withContext(Dispatchers.IO) { fetchRate(unit) }
            if (request != serial || currency != unit) return@launch
            if (result != null) {
                quote = result
                quoteStatus = result.date
                if (!s.busy)
                    s.change { raw.patched("fxRates" to rates.patched(unit to result.toJson())) }
            } else quoteStatus = if (quote == null) "点此手动设置汇率" else "离线 · 已缓存"
        }
    }
    // A remembered currency gets a fresh quote. Existing rows and explicit
    // capture rates keep the value the user already reviewed.
    LaunchedEffect(row.id) {
        if (source.isNotEmpty()) {
            focus.clearFocus()
            scroll.scrollTo(0)
        }
        if (!draft.edit && row.ref.isEmpty() && currency != BASE && quote == null)
            requestRate(currency)
    }
    fun rateOptions() {
        s.choose(
            Choice("1 $currency 可兑换多少人民币", listOf("手动输入汇率", "刷新参考汇率")) { action ->
                if (action.startsWith("刷新")) requestRate(currency)
                else {
                    request++
                    s.prompt("设置 $currency 汇率", quote?.text().orEmpty(), "最多 8 位小数", true) { v ->
                        val new = Rate.parse(v)
                        if (new == null) s.say("请输入有效汇率")
                        else {
                            quote = new
                            quoteStatus = "手动"
                        }
                    }
                }
            }
        )
    }
    fun editFlag() {
        focus.clearFocus()
        s.choose(
            Choice("账单标记", listOf("正常计入", "不计收支", "不计预算", "不计收支&预算"), row.flag.ifEmpty { "正常计入" }) {
                row = row.copy(flag = if (it == "正常计入") "" else it)
            }
        )
    }
    fun editTags() {
        focus.clearFocus()
        s.prompt("标签", row.tags) { row = row.copy(tags = it) }
    }
    fun more() {
        focus.clearFocus()
        val names = buildList {
            if (!row.move && row.ref.isBlank()) add("二级分类")
            if (row.move) add("手续费")
            if (row.type == "支出") add("优惠券")
            add("标签")
            add("账单标记")
            if (canCapture && !scan.reading) add("粘贴截图记账")
            if (!row.move && row.ref.isBlank()) add("不指定账户")
        }
        s.choose(
            Choice("更多选项", names) { name ->
                when (name) {
                    "粘贴截图记账" -> s.open("ocr", "paste", CaptureUnit(currency, quote))
                    "二级分类" -> selectSub()
                    "账单标记" -> editFlag()
                    "标签" -> editTags()
                    "不指定账户" -> {
                        row = row.copy(from = "")
                        picked = true
                    }
                    else -> {
                        val prior = if (name == "手续费") fee else coupon
                        if (b.hidden && draft.edit && prior != 0L) {
                            s.say("请先显示金额，再修改已有$name")
                            return@Choice
                        }
                        s.prompt("$name（$currency）", decimal(prior), "金额填实付", true) {
                            val value = parseCents(it.ifBlank { "0" })
                            if (value == null) s.say("请输入有效金额")
                            else if (name == "手续费") {
                                if (
                                    suggestion != null &&
                                        suggestion!!.amount + value - coupon !in 1..MAX_MONEY
                                ) {
                                    s.say("请核对含手续费的实付金额")
                                    return@prompt
                                }
                                fee = value
                                suggestion?.let {
                                    calculator = EntryAmount(decimal(it.amount + fee - coupon))
                                }
                            } else coupon = value
                        }
                    }
                }
            }
        )
    }
    fun account(incoming: Boolean) {
        focus.clearFocus()
        val ordered =
            if (row.type == "还款")
                b.accounts
                    .filter { it != (if (incoming) row.from else row.to) }
                    .sortedByDescending { b.isCredit(it) == incoming }
            else b.accounts
        s.chooseAccount(
            if (incoming) row.to else row.from,
            !row.move,
            title = if (incoming) "选择转入账户" else "选择付款账户",
            preferred = ordered,
        ) { name ->
            val exchange = row.move && name == (if (incoming) row.from else row.to)
            row =
                if (exchange) row.copy(from = row.to, to = row.from)
                else if (incoming) row.copy(to = name) else row.copy(from = name)
            if (suggestion?.card != row.to) clearSuggestion()
            if (incoming || row.type != "转账") picked = true
        }
    }
    fun editPictures() {
        if (scan.reading) return
        focus.clearFocus()
        s.open("photos", item = PhotoDraft(row.photos, pictures) { row = row.copy(photos = it) })
    }
    val savingsDirection = b.savingsDirection(row)
    fun press(key: String) {
        focus.clearFocus()
        if (s.busy || s.stack.lastOrNull() !== page) return
        try {
            if (key == "完成" && calculator.op.isEmpty()) {
                s.save(page, this@EntryBody) { account(false) }
                return
            }
            val operator = key == "+" || key == "−"
            if (suggestion != null) {
                if (operator) suggestion = null else clearSuggestion()
            }
            val reset = replace && (maskedPrefill || (!operator && key != "删除"))
            calculator = (if (reset) EntryAmount() else calculator).press(key)
            replace = false
        } catch (e: Exception) {
            s.error(e)
        }
    }
    Column(Modifier.fillMaxSize()) {
        SheetHeader(
            if (types.size == 1) types.first() else "记一笔",
            "选项",
            { more() },
            if (types.size == 1) null
            else
                ({
                    Segments(
                        types,
                        types.indexOf(row.type),
                        Modifier.widthIn(max = 252.dp).fillMaxWidth(),
                    ) {
                        switch(types[it])
                    }
                }),
        )
        BoxWithConstraints(Modifier.fillMaxWidth().weight(1f)) {
            val priceWidth = (maxWidth - 136.dp).coerceAtLeast(1.dp)
            val layout = EntryMetrics(maxWidth.value, maxHeight.value - 10f, row.move)
            val density = LocalDensity.current
            val keyboard =
                WindowInsets.ime.getBottom(density) - WindowInsets.navigationBars.getBottom(density)
            val ime =
                if (page === s.stack.lastOrNull() && focused) max(0, keyboard) / density.density
                else 0f
            val lift = remember { EntryLift() }
            val viewport = maxHeight.value
            LaunchedEffect(ime, focused, layout.metaEnd, viewport) {
                lift.update(layout.metaEnd, viewport, ime, focused)?.let {
                    scroll.scrollTo((it * density.density).roundToInt())
                }
            }
            val level = motion
            val arrival = remember { Animatable(1f) }
            LaunchedEffect(row.type) {
                if (level != Movement.Off && direction != 0) {
                    arrival.snapTo(0f)
                    arrival.animateTo(1f, level.spec(Motion.settle))
                }
            }
            fun Modifier.arrive(distance: Int = 16) = graphicsLayer {
                translationX =
                    if (level.full) (1 - arrival.value) * direction * distance.dp.toPx() else 0f
                alpha = .45f + .55f * arrival.value
            }
            Column(Modifier.fillMaxSize().verticalScroll(scroll)) {
                Column(
                    Modifier.fillMaxWidth()
                        .height(max(layout.end + 10, layout.metaEnd + 9 + ime).dp)
                        .padding(horizontal = layout.margin.dp)
                ) {
                    Row(
                        Modifier.fillMaxWidth().height(layout.head.dp),
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        Row(
                            Modifier.weight(1f)
                                .clip(round(15))
                                .then(
                                    if (!row.move && row.ref.isBlank()) Modifier.hit { selectSub() }
                                    else Modifier
                                )
                                .padding(vertical = 4.dp),
                            verticalAlignment = Alignment.CenterVertically,
                        ) {
                            Tile(
                                row.label,
                                min(46, (layout.head * .70f).roundToInt()),
                                row.category,
                            )
                            Space()
                            val label = b.label(row)
                            if (label.length <= 4)
                                FitLabel(label, 16, pal.ink, Semi, Modifier.weight(1f, false))
                            else T(label, 16, pal.ink, Semi, Modifier.weight(1f, false))
                            if (!row.move && row.ref.isBlank()) Glyph("ChevronDown", 16)
                        }
                        val figure = if (maskedPrefill) "••••" else calculator.display
                        val price = (if (currency == BASE) "¥" else "$currency ") + figure
                        val size = min(42, (layout.head * .69f).roundToInt())
                        val ink =
                            if (calculator.digits.isBlank() && calculator.op.isEmpty()) pal.muted
                            else pal.bill(row)
                        EntryAmountText(
                            price,
                            size,
                            ink,
                            Modifier.widthIn(max = priceWidth),
                            animate = level.full && !maskedPrefill && !b.hidden,
                        )
                    }
                    val foreign = currency != BASE
                    val fxProgress by
                        animateFloatAsState(
                            if (foreign) 1f else 0f,
                            level.spec(Motion.settle),
                            label = "外币记账工具",
                        )
                    val rateAlpha = remember { Animatable(if (foreign) 1f else 0f) }
                    LaunchedEffect(foreign) {
                        if (!foreign) rateAlpha.snapTo(0f)
                        else if (rateAlpha.value < 1f) {
                            if (level.full) delay(100)
                            rateAlpha.animateTo(1f, level.spec(Motion.fade))
                        }
                    }
                    Row(
                        Modifier.fillMaxWidth().height(44.dp),
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        Row(
                            Modifier.width(layout.selector.dp)
                                .fillMaxHeight()
                                .hit("选择记账币种", style = PressStyle.Key) {
                                    focus.clearFocus()
                                    s.pickCurrency(currency) { if (it != currency) requestRate(it) }
                                }
                                .padding(end = 3.dp, top = 4.dp, bottom = 4.dp)
                                .background(pal.paper, round(18)),
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.Center,
                        ) {
                            FitLabel(currency, 14, pal.tint, Semi)
                            Space(4)
                            Glyph("ChevronDown", 11, pal.tint)
                        }
                        if (canCapture) {
                            val available = layout.width - 2 * layout.margin - layout.selector
                            val width = mix(available * .5f, 44f, fxProgress.coerceIn(0f, 1f)).dp
                            val capture = CaptureUnit(currency, quote)
                            Box(Modifier.width(width)) {
                                OcrScreen(inline = true, capture = capture, compact = foreign)
                            }
                            EntryTool("Mic", "语音记账", Modifier.width(width), compact = foreign) {
                                focus.clearFocus()
                                if (!scan.reading) s.open("voice", item = capture)
                            }
                        }
                        if (foreign) {
                            val converted =
                                runCatching { quote?.convert(calculator.result) }.getOrNull()
                            Row(
                                Modifier.weight(1f)
                                    .fillMaxHeight()
                                    .graphicsLayer { alpha = rateAlpha.value }
                                    .hit("修改或刷新汇率", style = PressStyle.Key) {
                                        focus.clearFocus()
                                        rateOptions()
                                    }
                                    .padding(start = 3.dp, top = 4.dp, bottom = 4.dp)
                                    .background(pal.paper, round(18))
                                    .padding(horizontal = 7.dp),
                                verticalAlignment = Alignment.CenterVertically,
                            ) {
                                Column(Modifier.weight(1f), horizontalAlignment = Alignment.End) {
                                    AmountText(
                                        converted?.let { "折合 " + money(it, b.hidden) }
                                            ?: if (quote != null) "折算金额超限" else "点此设置汇率",
                                        13,
                                        pal.ink,
                                        Semi,
                                        Modifier.height(19.dp),
                                    )
                                    AmountText(
                                        (quote?.let { "× ${it.text()} · " } ?: "") + quoteStatus,
                                        11,
                                        pal.muted,
                                        Medium,
                                        Modifier.height(16.dp),
                                    )
                                }
                                Space(4)
                                Glyph("Pencil", 13, pal.tint)
                            }
                        } else if (!canCapture) {
                            Spacer(Modifier.weight(1f))
                            T("人民币 · 点左侧切换币种", 13, pal.muted)
                        }
                    }
                    Gap(layout.toolGap)
                    if (row.move)
                        TransferPanel(
                            row,
                            fee,
                            Modifier.height(layout.grid.dp).arrive(),
                            { account(it) },
                            upward && row.type == "转账",
                            calculator.result,
                            suggestion != null,
                            savingsDirection,
                            earmark,
                            { earmark = !earmark },
                        ) {
                            if (row.from.isBlank() || row.to.isBlank() || row.from == row.to) {
                                s.say("请选择两个不同的账户")
                                return@TransferPanel
                            }
                            upward = !upward
                            picked = true
                            row = row.copy(from = row.to, to = row.from)
                        }
                    else if (row.ref.isNotBlank()) {
                        val parent = b.byId[row.ref]
                        Box(
                            Modifier.fillMaxWidth()
                                .height(layout.grid.dp)
                                .background(pal.paper, round(22)),
                            contentAlignment = Alignment.Center,
                        ) {
                            Column(horizontalAlignment = Alignment.CenterHorizontally) {
                                T(parent?.let { b.label(it) } ?: "关联原单", 18, pal.ink, Semi)
                                Gap()
                                AmountText(
                                    "支出 " + money(parent?.amount ?: 0, b.hidden),
                                    15,
                                    pal.muted,
                                    Medium,
                                )
                                AmountText(
                                    "已退 " + money(b.refunded(row.ref), b.hidden),
                                    15,
                                    pal.muted,
                                    Medium,
                                )
                            }
                        }
                    } else
                        CategoryGrid(categories, row, Modifier.height(layout.grid.dp).arrive()) {
                            key ->
                            if (key == null)
                                s.open(
                                    "categories",
                                    item =
                                        CategoryPick(row.kind, "", row.category) {
                                            setCategory(it, "")
                                        },
                                )
                            else if (key == row.category) selectSub()
                            else {
                                setCategory(key, "")
                                if (key in listOf("游戏", "AI 订阅", "会员订阅", "付费会员")) selectSub()
                            }
                        }
                    Gap(layout.gap)
                    CardBox(radius = 17) {
                        Row(Modifier.fillMaxWidth().height(layout.meta.dp).arrive(7)) {
                            if (!row.move) {
                                EntryTool(
                                    "Wallet",
                                    b.accountName(row.from).ifBlank { "未指定" },
                                    Modifier.weight(.385f),
                                    badge = row.from.takeIf { it.isNotBlank() }?.let { s.badge(it) },
                                ) {
                                    account(false)
                                }
                                Box(
                                    Modifier.width(.5.dp)
                                        .height(17.dp)
                                        .align(Alignment.CenterVertically)
                                        .background(pal.line)
                                )
                            }
                            val remaining = if (row.move) 1f else .615f
                            EntryTool(
                                "Calendar",
                                dayLabel(row.day),
                                Modifier.weight(remaining * .55f),
                            ) {
                                focus.clearFocus()
                                s.chooseDay(LocalDate.parse(row.day)) {
                                    row = row.copy(date = pickedTimestamp(row.date, date = it))
                                    if (suggestion?.day != row.day) clearSuggestion()
                                }
                            }
                            Box(
                                Modifier.width(.5.dp)
                                    .height(17.dp)
                                    .align(Alignment.CenterVertically)
                                    .background(pal.line)
                            )
                            EntryTool(
                                "Clock",
                                row.time,
                                Modifier.weight(remaining * .45f),
                                compact = layout.width < 365,
                            ) {
                                focus.clearFocus()
                                s.chooseTime(LocalTime.parse(row.time)) {
                                    row = row.copy(date = pickedTimestamp(row.date, time = it))
                                }
                            }
                        }
                        Line()
                        Row(
                            Modifier.fillMaxWidth().height(layout.meta.dp).padding(start = 13.dp),
                            verticalAlignment = Alignment.CenterVertically,
                        ) {
                            Glyph("SquarePen", 17, pal.muted)
                            Space()
                            BasicTextField(
                                row.note,
                                { row = row.copy(note = it.take(500)) },
                                Modifier.weight(1f)
                                    .onFocusChanged { focused = it.isFocused }
                                    .reserveReturn()
                                    .padding(vertical = 2.dp),
                                singleLine = true,
                                textStyle = TextStyle(fontSize = 15.sp, color = pal.ink),
                                cursorBrush = SolidColor(pal.tint),
                                keyboardOptions = KeyboardOptions(imeAction = ImeAction.Done),
                                keyboardActions = KeyboardActions(onDone = { focus.clearFocus() }),
                                decorationBox = { inner ->
                                    Box {
                                        if (row.note.isEmpty()) T("添加备注…", 15, pal.muted)
                                        inner()
                                    }
                                },
                            )
                            val room = (layout.width - 2 * layout.margin - 164).coerceIn(0f, 178f)
                            val flagWidth =
                                if (row.flag.isBlank()) 0f
                                else
                                    min(
                                        room - if (row.tags.isEmpty()) 0 else 48,
                                        max(52f, row.flag.length * 12f + 16),
                                    )
                            val tagWidth =
                                min(room - flagWidth, max(48f, row.tags.length * 12f + 24))
                            if (flagWidth >= 16) EntryBadge(row.flag, flagWidth, ::editFlag)
                            if (row.tags.isNotEmpty() && tagWidth >= 16)
                                EntryBadge("#" + row.tags, tagWidth, ::editTags)
                            Row(
                                Modifier.width(55.dp)
                                    .fillMaxHeight()
                                    .hit("账单图片", click = ::editPictures),
                                verticalAlignment = Alignment.CenterVertically,
                                horizontalArrangement = Arrangement.Center,
                            ) {
                                val first = row.photos.firstOrNull()
                                if (first != null && !b.hidden)
                                    ArtPicture(
                                        first,
                                        Modifier.size(26.dp).clip(round(6)),
                                        photo = true,
                                        bytes = pictures[first],
                                    )
                                else
                                    Glyph(
                                        "ImagePlus",
                                        19,
                                        if (first == null) pal.muted else pal.tint,
                                    )
                                if (first != null)
                                    T(
                                        row.photos.size.toString(),
                                        13,
                                        pal.tint,
                                        Bold,
                                        Modifier.padding(start = 3.dp),
                                    )
                            }
                        }
                    }
                    Gap(layout.gap)
                    Keypad(Modifier.height(layout.keys.dp), layout, calculator.action, ::press)
                }
            }
        }
    }
}

@Composable
private fun EntryBadge(text: String, width: Float, action: () -> Unit) {
    Box(
        Modifier.width(width.dp)
            .fillMaxHeight()
            .hit(text, style = PressStyle.Key, click = action)
            .padding(horizontal = 2.dp),
        contentAlignment = Alignment.Center,
    ) {
        Box(
            Modifier.fillMaxWidth().height(24.dp).background(pal.soft, round(12)),
            contentAlignment = Alignment.Center,
        ) {
            T(text, 12, pal.tint, Semi, Modifier.padding(horizontal = 5.dp))
        }
    }
}

@Composable
internal fun EntryTool(
    icon: String,
    label: String,
    modifier: Modifier = Modifier,
    compact: Boolean = false,
    badge: String? = null,
    action: () -> Unit,
) {
    val capture = icon == "Mic" || icon == "ScanText"
    val level = motion
    val progress by
        animateFloatAsState(if (compact) 0f else 1f, level.spec(Motion.settle), label = "识别工具")
    Row(
        modifier
            .fillMaxHeight()
            .clipToBounds()
            .hit(label, style = PressStyle.Key, click = action)
            .then(
                if (capture)
                    Modifier.padding(
                            start = 3.dp,
                            end = if (icon == "Mic" && !compact) 0.dp else 3.dp,
                            top = 4.dp,
                            bottom = 4.dp,
                        )
                        .background(pal.paper, round(18))
                else Modifier.padding(horizontal = 3.dp)
            ),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.Center,
    ) {
        if (capture) {
            val short = if (icon == "Mic") "语音" else if (label.startsWith("识别中")) "识别中" else "识图"
            Box(Modifier.width(20.dp), contentAlignment = Alignment.Center) {
                Glyph(icon, 16, pal.tint)
            }
            Box(
                Modifier.width(((short.length * 14 + 6) * progress.coerceIn(0f, 1f)).dp)
                    .graphicsLayer { alpha = progress }
                    .clipToBounds()
            ) {
                T(
                    short,
                    14,
                    pal.ink,
                    Semi,
                    Modifier.wrapContentWidth(unbounded = true).padding(start = 4.dp),
                )
            }
        } else {
            if (badge != null) Tile(badge, 21)
            else if (!compact) Glyph(icon, if (icon == "Wallet") 16 else 14, pal.muted)
            if (!compact) Space(5)
            if (label.length <= 8) FitLabel(label, 14, pal.ink, Medium, Modifier.weight(1f, false))
            else T(label, 14, pal.ink, Medium, Modifier.weight(1f, false))
            if (icon == "Wallet") Glyph("ChevronDown", 10, pal.muted)
        }
    }
}

@Composable
private fun TransferPanel(
    r: Bill,
    fee: Long,
    modifier: Modifier,
    select: (Boolean) -> Unit,
    upward: Boolean,
    amount: Long,
    prefilled: Boolean,
    saving: Int,
    retained: Boolean,
    toggle: () -> Unit,
    reverse: () -> Unit,
) {
    val b = bk
    Box(
        modifier.fillMaxWidth().clip(round(22)).background(pal.paper),
        contentAlignment = Alignment.Center,
    ) {
        Column(Modifier.fillMaxSize()) {
            for (i in 0..1) {
                val incoming = (i == 1) != upward
                val key = if (incoming) r.to else r.from
                val name =
                    if (r.type == "还款") {
                        if (incoming) "还款至" else "付款账户"
                    } else if (incoming) "转入账户" else "转出账户"
                Row(
                    Modifier.weight(1f)
                        .fillMaxWidth()
                        .hit(name) { select(incoming) }
                        .padding(horizontal = 17.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    Tile(key, 43)
                    Space(12)
                    Column(Modifier.weight(1f)) {
                        T(name, 13, pal.muted)
                        Gap(3)
                        T(b.accountName(key).ifBlank { "请选择账户" }, 18, pal.ink, Semi)
                    }
                    b.funds(key)?.let {
                        Amount(it, 15, pal.muted, Modifier.weight(1.15f), TextAlign.End)
                    }
                    Glyph("ChevronRight", 19, pal.muted)
                }
                if (i == 0) Line()
            }
        }
        if (r.type == "转账") {
            val angle by
                animateFloatAsState(
                    if (upward) 180f else 0f,
                    motion.spec(Motion.settle),
                    label = "转账方向",
                )
            Row(
                verticalAlignment = Alignment.CenterVertically,
                modifier = Modifier.background(pal.paper, CircleShape),
            ) {
                IconTap(
                    "ArrowDown",
                    "切换转账方向",
                    Modifier.graphicsLayer { rotationZ = angle },
                    ink = pal.tint,
                    fill = pal.soft,
                    click = reverse,
                )
                if (saving != 0)
                    FitLabel(
                        if (retained) (if (saving > 0) "留在原账户" else "释放留存") else "已实际转账",
                        13,
                        pal.tint,
                        Medium,
                        Modifier.hit { toggle() }.padding(8.dp),
                    )
            }
        } else
            AmountText(
                if (fee > 0) "到账 " + money((amount - fee).coerceAtLeast(0L), b.hidden) + " · 仅记账"
                else if (prefilled) "已填剩余应还 · 仅记账" else "仅记账，不实际扣款",
                13,
                pal.muted,
                modifier = Modifier.background(pal.paper, CircleShape).padding(7.dp),
            )
    }
}

@Composable
private fun CategoryGrid(
    names: List<String>,
    r: Bill,
    modifier: Modifier,
    action: (String?) -> Unit,
) {
    val b = bk
    BoxWithConstraints(
        modifier
            .fillMaxWidth()
            .reserveReturn(edgeAllowed = true)
            .clip(round(22))
            .background(pal.paper)
            .padding(6.dp)
    ) {
        val rows =
            if (maxHeight < 148.dp) 2
            else (maxHeight.value / if (maxWidth < 318.dp) 57 else 61).toInt().coerceIn(3, 4)
        val count = names.size + if (r.category.isNotBlank() && r.category !in names) 1 else 0
        val cols = categoryColumns(count, rows)
        val top = names.take(rows * cols - 1).toMutableList()
        if (r.category.isNotBlank() && r.category !in top) {
            if (top.size >= rows * cols - 1) top.removeAt(top.lastIndex)
            top.add(r.category)
        }
        top.add("")
        val height = maxHeight / ((top.size + cols - 1) / cols)
        val labelSize =
            if (height < 56.dp || maxWidth.value / cols < 60) 12
            else if (maxWidth >= 366.dp) 14 else 13
        val size =
            minOf(
                36,
                (maxWidth.value / cols * .54f).roundToInt(),
                max(24, (height.value * .46f).roundToInt()),
            )
        Column(Modifier.fillMaxSize()) {
            for (line in top.chunked(cols)) {
                Row(Modifier.height(height)) {
                    for (key in line) {
                        val current = key == r.category
                        Column(
                            Modifier.weight(1f)
                                .fillMaxHeight()
                                .clip(round(14))
                                .background(if (current) pal.soft else Color.Transparent)
                                .then(
                                    if (current)
                                        Modifier.border(1.dp, pal.tint.copy(.48f), round(14))
                                    else Modifier
                                )
                                .hit { action(key.ifBlank { null }) },
                            horizontalAlignment = Alignment.CenterHorizontally,
                            verticalArrangement = Arrangement.Center,
                        ) {
                            if (key.isBlank()) Glyph("LayoutGrid", size - 1, pal.tint)
                            else
                                Box {
                                    Tile(key, size)
                                    if (current)
                                        Glyph(
                                            "CircleCheck",
                                            15,
                                            pal.tint,
                                            Modifier.align(Alignment.TopEnd)
                                                .offset(x = 7.dp, y = (-2).dp)
                                                .background(pal.paper, CircleShape),
                                        )
                                }
                            Gap(if (height < 60.dp) 2 else if (height < 71.dp) 4 else 5)
                            val label = if (key == "") "全部分类" else b.categoryName(r.kind, "", key)
                            if (label.length <= 5)
                                FitLabel(
                                    label,
                                    labelSize,
                                    if (current || key == "") pal.tint else pal.ink,
                                    if (current) Bold else Medium,
                                    Modifier.padding(horizontal = 1.dp),
                                )
                            else T(label, 12, if (current) pal.tint else pal.ink, Medium)
                        }
                    }
                    repeat(cols - line.size) { Spacer(Modifier.weight(1f)) }
                }
            }
        }
    }
}

@Composable
private fun Keypad(
    modifier: Modifier,
    layout: EntryMetrics,
    action: String,
    press: (String) -> Unit,
) {
    val gap = layout.keyGap
    val radius = min(Design.control, (layout.keyHeight * .31f).roundToInt())
    val b = bk
    val view = LocalView.current
    val config = LocalViewConfiguration.current
    val holdConfig =
        remember(config) {
            object : ViewConfiguration by config {
                override val longPressTimeoutMillis = CLEAR_HOLD_MS
            }
        }
    Column(modifier.fillMaxWidth(), verticalArrangement = Arrangement.spacedBy(gap.dp)) {
        for (line in entryKeys.chunked(4)) {
            Row(Modifier.weight(1f), horizontalArrangement = Arrangement.spacedBy(gap.dp)) {
                for ((index, key) in line.withIndex()) {
                    val ok = key == "完成"
                    val label = if (ok) action else key
                    val ink = if (ok) pal.onTint else pal.ink
                    val vibrate = !b.raw.flag("muteKeys")
                    val touch =
                        if (key == "删除") {
                            Modifier.combinedClickable(
                                interactionSource = null,
                                indication = LedgerPress(pal.dark, motion, PressStyle.Key),
                                onClickLabel = label,
                                onLongClickLabel = "清空金额",
                                onLongClick = {
                                    if (vibrate) view.pulse(Pulse.Light)
                                    press("清空")
                                },
                                onClick = {
                                    if (vibrate) view.pulse(Pulse.Key)
                                    press(key)
                                },
                            )
                        } else
                            Modifier.hit(
                                label,
                                pulse = Pulse.Key,
                                vibrate =
                                    vibrate && (label != "完成" || b.raw.flag("muteSaveFeedback")),
                            ) {
                                press(label)
                            }
                    CompositionLocalProvider(LocalViewConfiguration provides holdConfig) {
                        Box(
                            Modifier.weight(1f)
                                .fillMaxHeight()
                                .then(
                                    if (index != 3) Modifier.surfaceShadow(radius, KeyShadow, pal)
                                    else Modifier
                                )
                                .clip(round(radius))
                                .then(touch)
                                .background(
                                    when {
                                        ok -> pal.tint
                                        index == 3 -> pal.functionKey
                                        else -> pal.paper
                                    }
                                ),
                            contentAlignment = Alignment.Center,
                        ) {
                            if (key == "删除") Glyph("Delete", 21, ink, description = label)
                            else
                                FitLabel(
                                    label,
                                    if (label == "完成") Design.lead
                                    else if (!ok && layout.keyHeight < 44) 22 else 25,
                                    ink,
                                    if (ok) Semi else Medium,
                                )
                        }
                    }
                }
            }
        }
    }
}
