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
fun CategorySelector(spec: CategoryPick) {
    val s = rz
    val b = bk
    val child = spec.parent.isNotEmpty()
    val scope = if (!child) spec.kind else "${spec.kind}/${spec.parent}"
    val field = if (child) "extraItems" else "extraCats"
    val extra = b.raw.dict(field).strings(scope)
    val options = s.categoryOptions(spec.kind, spec.parent, true)
    val prefs = b.raw.dict("categoryPrefs").dict(scope)
    var query by rememberPage("query") { mutableStateOf("") }
    var manage by rememberPage("manage") { mutableStateOf(false) }
    val names =
        (if (child) listOf("") else emptyList()) +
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
                s.change("已添加", back = true, after = { spec.apply(v) }) {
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
            if (manage) "完成" else "管理",
            { manage = !manage },
        )
        Field(query, "搜索分类或关键词", Modifier.padding(horizontal = 16.dp), icon = "Search") {
            query = it
        }
        Gap(12)
        BoxWithConstraints(
            Modifier.weight(1f).padding(horizontal = 15.dp).clip(round(22)).background(pal.paper)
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
                                s.pop()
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
                                                    s.pop()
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
                        s.change("已添加游戏", back = true, after = { spec.apply(game) }) {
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
fun EntryScreen(draft: Draft) {
    val s = rz
    val b = bk
    val context = LocalContext.current
    var row by rememberPage("row") { mutableStateOf(draft.row) }
    val initial = draft.row
    var digits by
        rememberPage("digits") {
            mutableStateOf(if (initial.amount > 0) decimal(initial.original) else "")
        }
    var replace by rememberPage("replace") { mutableStateOf(initial.amount > 0) }
    val maskedPrefill = b.hidden && replace && draft.source.isEmpty()
    var currency by rememberPage("currency") { mutableStateOf(initial.currency) }
    var quote by rememberPage("quote") { mutableStateOf(initial.rate) }
    var quoteStatus by
        rememberPage("quoteStatus") { mutableStateOf(if (initial.rate != null) "已锁定" else "") }
    var request by rememberPage("request") { mutableIntStateOf(0) }
    var fee by rememberPage("fee") { mutableLongStateOf(initial.originalFee) }
    var coupon by rememberPage("coupon") { mutableLongStateOf(initial.originalCoupon) }
    var picked by
        rememberPage("picked") {
            mutableStateOf(
                draft.edit || draft.source.isNotBlank() || row.from.isNotBlank() && row.move
            )
        }
    val scope = rememberCoroutineScope()
    val types =
        when {
            initial.ref.isNotEmpty() || initial.type == "报销" -> listOf(initial.type)
            draft.source.isNotEmpty() || initial.type == "退款" -> listOf("支出", "收入", "退款")
            else -> kinds.take(4)
        }
    val categories = remember(b, row.kind) { s.categoryOptions(row.kind) }
    val drafts = rememberPage("drafts") { mutableMapOf<String, Triple<Bill, Long, Long>>() }
    fun setCategory(key: String, sub: String) {
        row =
            row.copy(
                category = key,
                sub = sub,
                from = if (picked) row.from else b.suggested(row.kind, key, sub),
            )
    }
    fun selectSub() {
        s.open(
            "categories",
            item = CategoryPick(row.kind, row.category, row.sub) { setCategory(row.category, it) },
        )
    }
    fun switch(type: String) {
        if (type == row.type) {
            return
        }
        drafts[row.type] = Triple(row, fee, coupon)
        val old = drafts[type]
        if (old != null) {
            row =
                old.first.copy(
                    date = row.date,
                    photos = row.photos,
                    note = row.note,
                    tags = row.tags,
                    flag = row.flag,
                )
            fee = old.second
            coupon = old.third
            return
        }
        val transfer = type == "转账" || type == "还款"
        val income = type == "收入"
        val category =
            if (transfer) ""
            else s.categoryOptions(if (income) "收入" else "支出").firstOrNull().orEmpty()
        val from =
            if (type == "还款") b.accounts.firstOrNull { !b.isCredit(it) }.orEmpty() else row.from
        val to =
            when (type) {
                "转账" -> b.accounts.firstOrNull { it != from }.orEmpty()
                "还款" -> b.accounts.filter { b.isCredit(it) && it != from }.singleOrNull().orEmpty()
                else -> ""
            }
        row = row.copy(type = type, category = category, sub = "", from = from, to = to)
        fee = 0
        coupon = 0
        if (!transfer && !picked) setCategory(category, "")
    }
    fun requestRate(unit: String) {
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
    LaunchedEffect(Unit) {
        if (!draft.edit && initial.ref.isEmpty() && currency != BASE && quote == null && request == 0)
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
    fun more() {
        val names = buildList {
            if (!row.move && row.ref.isBlank()) add("二级分类")
            if (row.move) add("手续费")
            if (row.type == "支出") add("优惠券")
            add("标签")
            add("账单标记")
            if (!draft.edit && draft.source.isBlank()) add("粘贴截图记账")
            if (!row.move && row.ref.isBlank()) add("不指定账户")
        }
        s.choose(
            Choice("更多选项", names) { name ->
                when (name) {
                    "粘贴截图记账" -> s.open("ocr", "paste", CaptureUnit(currency, quote))
                    "二级分类" -> selectSub()
                    "账单标记" ->
                        s.choose(
                            Choice(
                                name,
                                listOf("正常计入", "不计收支", "不计预算", "不计收支&预算"),
                                row.flag.ifEmpty { "正常计入" },
                            ) {
                                row = row.copy(flag = if (it == "正常计入") "" else it)
                            }
                        )
                    "标签" -> s.prompt("标签", row.tags) { row = row.copy(tags = it) }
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
                            else if (name == "手续费") fee = value else coupon = value
                        }
                    }
                }
            }
        )
    }
    fun account(incoming: Boolean) {
        val ordered =
            if (row.type == "还款") b.accounts.sortedByDescending { b.isCredit(it) == incoming }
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
            picked = true
        }
    }
    fun editPictures() {
        s.open("photos", item = PhotoDraft(row.photos) { row = row.copy(photos = it) })
    }
    var upward by rememberPage("upward") { mutableStateOf(false) }
    val savingsDirection = b.savingsDirection(row)
    var earmark by rememberPage("earmark") { mutableStateOf(initial.reserve != 0L) }
    val focus = LocalFocusManager.current
    fun press(key: String) {
        focus.clearFocus()
        if (key == "完成") {
            val amount = parseCents(digits) ?: 0
            if (
                !draft.edit &&
                    initial.type == "还款" &&
                    replace &&
                    initial.amount > 0 &&
                    (row.to != initial.to ||
                        row.day != initial.day ||
                        currency != initial.currency ||
                        b.cycles(row.to).none {
                            it.id == initial.data.str("statementID") &&
                                it.remaining >= initial.amount
                        } && initial.data.has("statementID"))
            ) {
                replace = false
                digits = ""
                s.say("账期、日期或账户已变化，请重新输入实际还款金额")
                return
            }
            try {
                s.save(
                    row.copy(
                            data =
                                row.data.patched(
                                    "savingsFlow" to savingsDirection.takeIf { it != 0 && earmark }
                                )
                        )
                        .priced(
                            amount,
                            if (row.move || draft.edit) fee else 0,
                            coupon,
                            currency,
                            quote,
                        ),
                    draft.edit,
                )
            } catch (e: Exception) {
                s.error(e)
            }
            return
        }
        val old = if (replace && (maskedPrefill || key != "删除")) "" else digits
        replace = false
        val next =
            when (key) {
                "删除" -> old.dropLast(1)
                "清空" -> ""
                "." -> if ("." in old) old else old.ifEmpty { "0" } + "."
                else -> (if (old == "0") key else old + key).let { if (it == "00") "0" else it }
            }
        if (next.isEmpty() || parseCents(next) != null) digits = next
    }
    val ime =
        s.sheets.layers.lastOrNull() === LocalRoute.current &&
            WindowInsets.ime.getBottom(LocalDensity.current) > 0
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
            // The numeric keyboard must retain real hit areas on short displays.
            // Compress the quick categories first, then let very short windows scroll.
            val compact = maxHeight < 550.dp
            val priceWidth = (maxWidth - 126.dp).coerceAtLeast(1.dp)
            val height =
                maxOf(
                    maxHeight,
                    when {
                        ime -> 248.dp
                        row.move || row.ref.isNotEmpty() -> 502.dp
                        else -> 397.dp
                    },
                )
            val layout = EntryMetrics(maxWidth.value, height.value)
            val keypadHeight = layout.keys.dp
            val level = motion
            val arrival = remember { Animatable(1f) }
            LaunchedEffect(row.type) {
                if (level.full) {
                    arrival.snapTo(0f)
                    arrival.animateTo(1f, tween(Motion.settle))
                }
            }
            fun Modifier.arrive() = graphicsLayer {
                translationX =
                    (1 - arrival.value) * if (row.type == "支出") -14.dp.toPx() else 14.dp.toPx()
                alpha = .45f + .55f * arrival.value
            }
            Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState())) {
                Column(
                    Modifier.fillMaxWidth()
                        .height(height)
                        .padding(horizontal = layout.margin.dp)
                        .padding(bottom = if (compact) 5.dp else 9.dp)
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
                            Tile(row.label, if (compact) 34 else 39, row.category)
                            Space()
                            val label = b.label(row)
                            if (label.length <= 4)
                                FitLabel(label, 16, pal.ink, Semi, Modifier.weight(1f, false))
                            else T(label, 16, pal.ink, Semi, Modifier.weight(1f, false))
                            if (!row.move && row.ref.isBlank()) Glyph("ChevronDown", 16)
                        }
                        val figure =
                            if (maskedPrefill) "••••"
                            else digits.ifEmpty { "0" }.let { if ('.' in it) it else "$it.00" }
                        val price = (if (currency == BASE) "¥" else "$currency ") + figure
                        val size = min(42, (layout.head * .69f).roundToInt())
                        val ink = if (digits.isBlank()) pal.muted else pal.bill(row)
                        if (maskedPrefill || !level.full)
                            AmountText(
                                price,
                                size,
                                ink,
                                Heavy,
                                Modifier.widthIn(max = priceWidth),
                                TextAlign.End,
                            )
                        else
                            AnimatedContent(
                                price,
                                Modifier.widthIn(max = priceWidth),
                                contentAlignment = Alignment.CenterEnd,
                                transitionSpec = {
                                    val direction =
                                        if (targetState.length >= initialState.length) -1 else 1
                                    (slideInVertically(tween(Motion.tap)) { direction * it } +
                                            fadeIn(tween(Motion.tap)))
                                        .togetherWith(
                                            slideOutVertically(tween(Motion.tap)) {
                                                -direction * it
                                            } + fadeOut(tween(Motion.fade))
                                        )
                                        .using(null)
                                },
                                label = "金额按键",
                            ) { value ->
                                AmountText(value, size, ink, Heavy, align = TextAlign.End)
                            }
                    }
                    val canCapture = draft.source.isBlank() && !draft.edit && row.ref.isEmpty()
                    val fxProgress by animateFloatAsState(
                        if (currency == BASE) 0f else 1f,
                        tween(level.ms(Motion.settle)),
                        label = "外币记账工具",
                    )
                    Row(
                        Modifier.fillMaxWidth().height(44.dp),
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        Row(
                            Modifier.width(74.dp).clip(round(14))
                                .hit("选择记账币种") {
                                    s.pickCurrency(currency) { if (it != currency) requestRate(it) }
                                }
                                .padding(9.dp),
                            verticalAlignment = Alignment.CenterVertically,
                        ) {
                            FitLabel(currency, 15, pal.tint, Semi, Modifier.widthIn(max = 40.dp))
                            Space(4)
                            Glyph("ChevronDown", 14, pal.tint)
                        }
                        if (canCapture) {
                            val available = (layout.width - 2 * layout.margin - 74f).coerceAtLeast(88f)
                            val width = mix(available * .42f, 44f, fxProgress).dp
                            val capture = CaptureUnit(currency, quote)
                            Spacer(Modifier.width((available * .16f * (1f - fxProgress)).dp))
                            Box(Modifier.width(width)) {
                                OcrScreen(inline = true, capture = capture, compact = currency != BASE)
                            }
                            EntryTool("Mic", "语音记账", Modifier.width(width), compact = currency != BASE) {
                                s.open("voice", item = capture)
                            }
                        } else if (currency == BASE) Spacer(Modifier.weight(1f))
                        if (currency != BASE) {
                            val converted =
                                runCatching { quote?.convert(parseCents(digits) ?: 0L) }.getOrNull()
                            Column(
                                Modifier.weight(1f).graphicsLayer { alpha = fxProgress }.hit("设置汇率") { rateOptions() },
                                horizontalAlignment = Alignment.End,
                            ) {
                                AmountText(
                                    converted?.let { "折合 " + money(it, b.hidden) } ?: "手动设置汇率",
                                    15,
                                    pal.ink,
                                    Semi,
                                    Modifier.heightIn(max = 22.dp),
                                )
                                AmountText(
                                    (quote?.let { "× ${it.text()} · " } ?: "") + quoteStatus,
                                    12,
                                    pal.muted,
                                    Medium,
                                )
                            }
                            Glyph(
                                "Pencil",
                                16,
                                pal.tint,
                                Modifier.graphicsLayer { alpha = fxProgress }.padding(start = 4.dp).hit { rateOptions() },
                            )
                        } else if (draft.source.isNotBlank())
                            T("${draft.source} · 请核对后点完成", 13, pal.tint, Medium)
                        else if (!canCapture) T("人民币 · 点左侧切换币种", 13, pal.muted)
                    }
                    if (!ime) {
                        if (row.move)
                            TransferPanel(
                                row,
                                fee,
                                Modifier.weight(3.96f).arrive(),
                                { account(it) },
                                upward && row.type == "转账",
                                parseCents(digits) ?: 0L,
                                savingsDirection,
                                earmark,
                                { earmark = !earmark },
                            ) {
                                upward = !upward
                                row = row.copy(from = row.to, to = row.from)
                            }
                        else if (row.ref.isNotBlank()) {
                            val parent = b.byId[row.ref]
                            Box(
                                Modifier.fillMaxWidth()
                                    .weight(3.96f)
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
                            CategoryGrid(categories, row, Modifier.weight(3.96f).arrive()) { key ->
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
                    }
                    Gap(if (compact) 4 else 7)
                    CardBox(radius = 17) {
                        Row(Modifier.fillMaxWidth().height(layout.meta.dp)) {
                            if (!row.move)
                                EntryTool(
                                    "Wallet",
                                    b.accountName(row.from).ifBlank { "未指定" },
                                    Modifier.weight(1.45f),
                                ) {
                                    account(false)
                                }
                            EntryTool("Calendar", dayLabel(row.day), Modifier.weight(1.2f)) {
                                s.chooseDay(LocalDate.parse(row.day)) {
                                    row = row.copy(date = pickedTimestamp(row.date, date = it))
                                }
                            }
                            EntryTool("Clock", row.time, Modifier.weight(1f)) {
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
                                Modifier.weight(1f).padding(vertical = 2.dp),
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
                            if (row.photos.isNotEmpty())
                                T(row.photos.size.toString(), 13, pal.tint, Bold)
                            IconTap(
                                "ImagePlus",
                                "账单图片",
                                ink = if (row.photos.isEmpty()) pal.muted else pal.tint,
                                size = 20,
                            ) {
                                editPictures()
                            }
                        }
                    }
                    if (!ime) {
                        Gap(if (compact) 4 else 8)
                        Keypad(Modifier.height(keypadHeight), layout.keyGap, ::press)
                    } else {
                        Gap(10)
                        CTA("完成备注") { focus.clearFocus() }
                    }
                }
            }
        }
    }
}

@Composable
internal fun EntryTool(
    icon: String,
    label: String,
    modifier: Modifier = Modifier,
    compact: Boolean = false,
    action: () -> Unit,
) {
    Row(
        modifier
            .fillMaxHeight()
            .clip(round(14))
            .hit(label, click = action)
            .padding(horizontal = 3.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.Center,
    ) {
        Glyph(icon, 17, if (icon == "Mic" || icon == "ScanText") pal.tint else pal.muted)
        if (icon == "Mic" || icon == "ScanText") {
            val ms = motion.ms(Motion.tap)
            AnimatedVisibility(
                !compact,
                enter = expandHorizontally(tween(ms)) + fadeIn(tween(ms)),
                exit = shrinkHorizontally(tween(ms)) + fadeOut(tween(ms)),
            ) {
                FitLabel(label, 14, pal.ink, Medium, Modifier.padding(start = 5.dp))
            }
        } else {
            Space(5)
            if (label.length <= 8) FitLabel(label, 14, pal.ink, Medium, Modifier.weight(1f, false))
            else T(label, 14, pal.ink, Medium, Modifier.weight(1f, false))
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
                    tween(motion.ms(Motion.settle)),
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
                else if (r.data.has("statementID")) "已填剩余应还 · 仅记账" else "仅记账，不实际扣款",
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
        modifier.fillMaxWidth().clip(round(22)).background(pal.paper).padding(6.dp)
    ) {
        val rows =
            when {
                maxHeight >= 235.dp -> 4
                maxHeight >= 146.dp -> 3
                maxHeight >= 98.dp -> 2
                else -> 1
            }
        val cols = categoryColumns(names.size, rows)
        val top = names.take(rows * cols - 1).toMutableList()
        if (r.category.isNotBlank() && r.category !in top) {
            if (top.size >= rows * cols - 1) top.removeAt(top.lastIndex)
            top.add(r.category)
        }
        top.add("")
        val height = maxHeight / rows
        val size =
            min((height.value * .49f).roundToInt(), (height.value - 16).toInt()).coerceIn(14, 36)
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
                            Gap(if (height > 55.dp) 4 else 2)
                            val label = if (key == "") "全部分类" else b.categoryName(r.kind, "", key)
                            if (label.length <= 5)
                                FitLabel(
                                    label,
                                    if (height < 56.dp) 11 else 12,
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
private fun Keypad(modifier: Modifier, gap: Int, press: (String) -> Unit) {
    val b = bk
    val keys =
        listOf(
            listOf("1", "4", "7", "."),
            listOf("2", "5", "8", "0"),
            listOf("3", "6", "9", "00"),
            listOf("删除", "清空", "完成"),
        )
    Row(modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(gap.dp)) {
        keys.forEach { column ->
            Column(
                Modifier.weight(1f).fillMaxHeight(),
                verticalArrangement = Arrangement.spacedBy(gap.dp),
            ) {
                for (label in column) {
                    val ok = label == "完成"
                    val ink = if (ok) pal.onTint else pal.ink
                    Box(
                        Modifier.weight(if (ok) 2.1f else 1f)
                            .fillMaxWidth()
                            .clip(round(14))
                            .background(if (ok) pal.tint else pal.paper)
                            .hit(
                                label,
                                pulse = Pulse.Key,
                                vibrate =
                                    !b.raw.flag("muteKeys") &&
                                        (label != "完成" || b.raw.flag("muteSaveFeedback")),
                            ) {
                                press(label)
                            },
                        contentAlignment = Alignment.Center,
                    ) {
                        if (label == "删除") Glyph("Delete", 23, ink, description = label)
                        else
                            FitLabel(
                                label,
                                if (ok || label == "清空") 17 else 24,
                                ink,
                                if (ok) Semi else Medium,
                            )
                    }
                }
            }
        }
    }
}
