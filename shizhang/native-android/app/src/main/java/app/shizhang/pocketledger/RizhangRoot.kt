package app.shizhang.pocketledger

import androidx.activity.compose.BackHandler
import androidx.activity.compose.LocalActivity
import androidx.compose.animation.*
import androidx.compose.animation.core.*
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.shape.*
import androidx.compose.foundation.text.*
import androidx.compose.foundation.text.selection.LocalTextSelectionColors
import androidx.compose.foundation.text.selection.TextSelectionColors
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveableStateHolder
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.*
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.onGloballyPositioned
import androidx.compose.ui.layout.positionInRoot
import androidx.compose.ui.platform.*
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.input.*
import androidx.compose.ui.text.style.*
import androidx.compose.ui.unit.*
import androidx.core.view.WindowCompat
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*

@Composable
fun RizhangRoot(s: RzState) {
    val book = s.book
    val dark =
        when (if (s.loaded) book.raw.str("theme") else s.launchTheme) {
            "dark" -> true
            "light" -> false
            else -> isSystemInDarkTheme()
        }
    val colors = remember(book, dark) { Palette(dark, book) }
    val view = LocalView.current
    val window = requireNotNull(LocalActivity.current).window
    SideEffect {
        view.isSoundEffectsEnabled = false
        if (android.os.Build.VERSION.SDK_INT >= 29) view.isForceDarkAllowed = false
        WindowCompat.getInsetsController(window, view).apply {
            isAppearanceLightStatusBars = !dark
            isAppearanceLightNavigationBars = !dark
        }
    }
    val level =
        if (!android.animation.ValueAnimator.areAnimatorsEnabled()) Movement.Off
        else Movement.entries[s.preferredMotion.coerceIn(0, 2)]
    val material =
        (if (dark) darkColorScheme() else lightColorScheme()).copy(
            primary = colors.tint,
            onPrimary = colors.onTint,
            background = colors.bg,
            surface = colors.paper,
            onSurface = colors.ink,
        )
    CompositionLocalProvider(LocalLedger provides s, LocalInk provides colors) {
        MaterialTheme(colorScheme = material) {
            CompositionLocalProvider(
                LocalIndication provides LedgerPress,
                LocalMotion provides level,
                LocalOverscrollFactory provides null,
                LocalTextSelectionColors provides
                    TextSelectionColors(colors.tint, colors.tint.copy(.25f)),
            ) {
                val focus = LocalFocusManager.current
                val navBar = WindowInsets.navigationBars.asPaddingValues().calculateBottomPadding()
                val inset = WindowInsets.statusBars.asPaddingValues().calculateTopPadding()
                val depth = s.stack.size
                val layers = s.sheets.layers.toList()
                val top = layers.lastOrNull()
                LaunchedEffect(top?.serial, top?.closing) { focus.clearFocus(force = true) }
                val scrim = rgb(if (dark) 0x080d17 else 0x0f1729)
                Box(
                    Modifier.fillMaxSize().routeTouches(s).drawBehind {
                        drawRect(lerp(colors.bg, rgb(0x11151d), s.sheets.coverage))
                    }
                ) {
                    Box(
                        Modifier.fillMaxSize()
                            .then(
                                if (top != null || s.busy) Modifier.clearAndSetSemantics {}
                                else Modifier
                            )
                            .drawWithContent {
                                drawContent()
                                drawRect(scrim, alpha = .30f * s.sheets.coverage)
                            }
                            .graphicsLayer {
                                val coverage = s.sheets.coverage
                                val wallet = top?.item as? WalletFlight
                                val sheetAmount =
                                    if (wallet != null) deckRetreat(wallet.source, coverage)
                                    else coverage
                                scaleX = if (level.full) 1f - .041f * sheetAmount else 1f
                                translationX =
                                    if (level.full)
                                        -(top?.side ?: 0f) *
                                            min(54.dp.toPx(), size.width * .14f) *
                                            sheetAmount *
                                            (1 - sheetAmount) *
                                            4
                                    else 0f
                                scaleY = scaleX
                                transformOrigin = TransformOrigin(.5f, .04f)
                                shape = RoundedCornerShape((24 * sheetAmount).dp)
                                clip = sheetAmount > 0f
                            }
                            .background(colors.bg)
                            .padding(top = inset)
                    ) {
                        when {
                            s.readError != null ->
                                Column(Modifier.align(Alignment.Center)) {
                                    Placeholder("已暂停写入", s.readError!!, "ShieldCheck")
                                }
                            !s.loaded -> BusyMark(Modifier.align(Alignment.Center).size(32.dp))
                            else -> {
                                key(s.active, s.tabSession) {
                                    val tabs = rememberSaveableStateHolder()
                                    tabs.SaveableStateProvider(if (s.tab <= 1) 0 else s.tab) {
                                        when (s.tab) {
                                            0,
                                            1 -> LedgerTabs()
                                            3 -> ReportScreen()
                                            4 -> WalletScreen()
                                        }
                                    }
                                }
                                BottomBar(
                                    Modifier.align(Alignment.BottomCenter)
                                        .padding(bottom = navBar + 9.dp)
                                )
                            }
                        }
                    }
                    layers.forEachIndexed { i, page ->
                        key(page.serial) {
                            DriveSheet(s, page, level)
                            val visibility =
                                if (page !== top || page.closing || s.busy)
                                    Modifier.clearAndSetSemantics {}
                                else Modifier
                            val panel =
                                when (val item = page.item) {
                                    is DatePick ->
                                        Modifier.height(if (item.home) 552.dp else 504.dp)
                                    is TimePick -> Modifier.height(344.dp)
                                    is Question,
                                    is Input -> Modifier.wrapContentHeight()
                                    is Choice ->
                                        if (item.compact)
                                            Modifier.height(
                                                (98 + item.list.size.coerceAtLeast(2) * 59).dp
                                            )
                                        else Modifier.fillMaxHeight()
                                    is CategoryPick ->
                                        if (item.parent.isNotEmpty())
                                            Modifier.fillMaxHeight(
                                                animateFloatAsState(
                                                        if (page.expanded) 1f else .64f,
                                                        tween(level.ms(Motion.settle)),
                                                        label = "展开分类",
                                                    )
                                                    .value
                                            )
                                        else Modifier.fillMaxHeight()
                                    else -> Modifier.fillMaxHeight()
                                }
                            Box(
                                Modifier.align(Alignment.BottomCenter)
                                    .fillMaxWidth()
                                    .padding(top = inset + 12.dp)
                                    .onGloballyPositioned {
                                        page.topY = it.positionInRoot().y
                                        page.panelHeight = it.size.height.toFloat()
                                    }
                                    .returnGesture(page, s, level)
                                    .graphicsLayer {
                                        var under = 0f
                                        for (j in i + 1 until layers.size) under +=
                                            layers[j].progress
                                        under = under.coerceAtMost(2f)
                                        val moving = level.full || page.tracking
                                        val shift = if (moving) 1 - page.progress else 0f
                                        translationX = size.width * shift * page.side
                                        translationY =
                                            (if (page.side == 0f) size.height * shift else 0f) -
                                                if (level.full) under * 10.dp.toPx() else 0f
                                        alpha = if (moving) 1f else page.progress
                                        if (page.item is RecordSource && level.full) {
                                            alpha = fraction(page.progress * 1.82f)
                                            translationY = shift * shift * 26.dp.toPx()
                                            translationX = 0f
                                        }
                                        if (page.item is WalletFlight && level.full) {
                                            alpha = phase(page.progress, .52f, 1f)
                                            translationY = (1 - alpha) * 23.dp.toPx()
                                            translationX = 0f
                                        }
                                        scaleX = if (level.full) 1f - under * .04f else 1f
                                        scaleY = scaleX
                                        transformOrigin = TransformOrigin(.5f, 0f)
                                    }
                                    .clip(RoundedCornerShape(topStart = 28.dp, topEnd = 28.dp))
                                    .background(colors.sheet)
                                    .drawWithContent {
                                        drawContent()
                                        var cover = 0f
                                        for (j in i + 1 until layers.size) cover =
                                            max(cover, layers[j].progress)
                                        if (cover > 0f) drawRect(scrim, alpha = cover * .22f)
                                    }
                                    .pointerInput(focus) {
                                        detectTapGestures { focus.clearFocus() }
                                    }
                                    .then(visibility)
                                    .navigationBarsPadding()
                                    .then(if (page === top) Modifier.imePadding() else Modifier)
                                    .then(panel)
                                    .then(
                                        if (page.item is RecordSource && level.full)
                                            Modifier.onGloballyPositioned { page.item.panel = it }
                                        else Modifier
                                    )
                            ) {
                                LayerBody(page)
                            }
                            if (level.full && page.item is WalletFlight) WalletTurn(page, page.item)
                            if (level.full && page.item is RecordSource)
                                RecordFlight(page, page.item)
                        }
                    }
                    // Fast preferences writes don't need any visual interruption.
                    var showProgress by remember { mutableStateOf(false) }
                    LaunchedEffect(s.busy) {
                        if (s.busy) delay(240)
                        showProgress = s.busy
                    }
                    if (s.busy && showProgress) {
                        BusyMark(
                            Modifier.align(Alignment.Center)
                                .background(colors.floating, CircleShape)
                                .padding(14.dp)
                                .size(28.dp)
                        )
                    }
                    s.banner?.let { message ->
                        if (
                            message.undo != null &&
                                message.text in listOf("已记一笔", "已存入", "修改已保存", "已取回") &&
                                !book.raw.flag("muteSaveFeedback") &&
                                level != Movement.Off
                        ) {
                            key(message.id) { Celebration(message.text) }
                        }
                        LaunchedEffect(message.id) {
                            if (message.undo != null && !book.raw.flag("muteSaveFeedback")) {
                                view.pulse(Pulse.Save)
                            }
                            delay(if (message.undo == null) 3200 else 5000)
                            if (s.banner === message) s.banner = null
                        }
                        Row(
                            Modifier.align(Alignment.BottomCenter)
                                .navigationBarsPadding()
                                .imePadding()
                                .padding(bottom = if (depth > 0) 24.dp else 91.dp)
                                .padding(horizontal = 20.dp)
                                .shadow(8.dp, round(22))
                                .clip(round(22))
                                .background(colors.ink, round(22))
                                .then(
                                    if (message.undo != null)
                                        Modifier.hit("撤销") {
                                            s.banner = null
                                            message.undo.invoke()
                                        }
                                    else Modifier
                                )
                                .padding(horizontal = 18.dp, vertical = 12.dp),
                            verticalAlignment = Alignment.CenterVertically,
                        ) {
                            T(
                                if (message.undo != null && message.text != "已移出分类") "撤销上笔"
                                else message.text,
                                14,
                                colors.paper,
                                Semi,
                                Modifier.weight(1f, false),
                                lines = 3,
                            )
                            if (message.undo != null) {
                                Space(10)
                                Glyph("Undo2", 17, colors.paper)
                            }
                        }
                    }
                }
                BackHandler(enabled = s.busy || layers.isNotEmpty() || s.tab != 0) {
                    if (!s.busy && top?.closing != true) {
                        if (depth > 0) s.pop() else s.tab = 0
                    }
                }
                LaunchedEffect(s.foreground, s.loaded, s.pendingRoute, s.busy) {
                    if (s.foreground && s.loaded && !s.busy && s.pendingRoute.isNotBlank()) {
                        when (val link = s.pendingRoute) {
                            "entry" -> s.entry()
                            "ocr",
                            "voice" -> s.open(link)
                        }
                        s.pendingRoute = ""
                    }
                }
                LaunchedEffect(
                    s.foreground,
                    s.loaded,
                    s.active,
                    s.busy,
                    depth,
                    s.banner,
                    s.pendingRoute,
                ) {
                    if (
                        s.foreground &&
                            s.loaded &&
                            !s.busy &&
                            depth == 0 &&
                            s.banner == null &&
                            s.pendingRoute.isBlank()
                    ) {
                        delay(750)
                        s.checkDue()
                    }
                }
                LaunchedEffect(s.foreground, s.loaded) {
                    while (s.loaded && s.foreground) {
                        s.tick()
                        delay(60_000)
                    }
                }
            }
        }
    }
}

@Composable
fun BottomBar(modifier: Modifier = Modifier) {
    val s = rz
    val labels = listOf("账单", "月历", "记一笔", "收支统计", "钱包")
    val icons = listOf("ReceiptText", "CalendarDays", "Plus", "ChartColumn", "Wallet")
    val position by
        animateFloatAsState(
            s.tab.toFloat(),
            if (motion.full) spring(.81f, 420f) else tween(motion.ms(Motion.tap)),
            label = "浮动指示器",
        )
    BoxWithConstraints(
        modifier
            .padding(horizontal = 19.dp)
            .fillMaxWidth()
            .height(66.dp)
            .glass(CircleShape, 14)
            .padding(5.dp)
    ) {
        val unit = maxWidth / 5
        Box(
            Modifier.offset { IntOffset((unit * position).roundToPx(), 0) }
                .width(unit)
                .fillMaxHeight()
                .graphicsLayer {
                    val stretch = abs(position - s.tab).coerceIn(0f, 1f)
                    scaleX = 1 + .17f * stretch
                    scaleY = 1 - .09f * stretch
                }
                .clip(CircleShape)
                .background(pal.soft)
        )
        Row(Modifier.fillMaxSize(), verticalAlignment = Alignment.CenterVertically) {
            icons.forEachIndexed { i, name ->
                val selected = i == s.tab
                Box(
                    Modifier.weight(1f)
                        .fillMaxHeight()
                        .clip(CircleShape)
                        .semantics { this.selected = selected }
                        .hit(labels[i]) {
                            if (i == 2) s.entry()
                            else {
                                if (i == 0 && s.tab == 1) s.tickets.filter = "全部"
                                s.tab = i
                                s.banner = null
                            }
                        },
                    contentAlignment = Alignment.Center,
                ) {
                    if (i == 2)
                        Box(
                            Modifier.size(34.dp).background(pal.tint, CircleShape),
                            contentAlignment = Alignment.Center,
                        ) {
                            Glyph(name, 25, pal.onTint, description = labels[i])
                        }
                    else
                        Glyph(
                            name,
                            22,
                            if (selected) pal.tint else pal.ink,
                            description = labels[i],
                        )
                }
            }
        }
    }
}

@Composable
fun Header(
    title: String,
    showDay: Boolean = true,
    showWeek: Boolean = false,
    yearOnly: Boolean = false,
    shownDay: LocalDate? = null,
    onDate: ((LocalDate) -> Unit)? = null,
) {
    val s = rz
    val displayDay = shownDay ?: s.day
    Row(
        Modifier.fillMaxWidth().height(66.dp).padding(start = 20.dp, end = 14.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Row(
            Modifier.weight(1f)
                .then(
                    if (showDay)
                        Modifier.hit(if (yearOnly) "选择年份" else "选择日期") {
                            val applyDate = onDate ?: { value: LocalDate -> s.day = value }
                            if (yearOnly) {
                                val years =
                                    (s.book.months.keys.map { it.take(4) } +
                                            s.day.year.toString() +
                                            LocalDate.now().year.toString())
                                        .distinct()
                                        .sortedDescending()
                                s.choose(
                                    Choice(
                                        "选择年份",
                                        years,
                                        s.day.year.toString(),
                                        show = { "${it}年" },
                                    ) {
                                        applyDate(displayDay.withYear(it.toInt()))
                                    }
                                )
                            } else {
                                s.chooseDay(displayDay, home = true, done = applyDate)
                            }
                        }
                    else Modifier
                )
                .height(48.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            FitLabel(title, 25, pal.ink, Heavy, Modifier.weight(1f, false))
            if (showDay) {
                Space(3)
                Glyph("ChevronDown", 17)
            }
            if (showWeek) {
                Space(7)
                FitLabel(
                    "周" + "一二三四五六日"[displayDay.dayOfWeek.value - 1],
                    14,
                    pal.muted,
                    Medium,
                    Modifier.widthIn(max = 36.dp),
                )
            }
        }
        if (showDay && shownDay == null && s.day != LocalDate.now()) {
            Space()
            FitLabel(
                "今天",
                14,
                pal.tint,
                Medium,
                Modifier.hit("回到今天") {
                        if (onDate != null) onDate(LocalDate.now()) else s.day = LocalDate.now()
                    }
                    .widthIn(max = 48.dp)
                    .padding(6.dp),
            )
        }
        IconTap("Search", "搜索账单", Modifier.glass(), size = 19) {
            s.open("list", item = ListFilter("搜索账单"))
        }
        Space(9)
        IconTap("Settings", "设置", Modifier.glass(), size = 19) { s.open("settings") }
    }
}

@Composable
fun SheetHeader(
    title: String,
    action: String = "",
    onAction: (() -> Unit)? = null,
    center: (@Composable () -> Unit)? = null,
) {
    val s = rz
    val nested = LocalRoute.current !== s.sheets.layers.firstOrNull()
    Box(Modifier.fillMaxWidth().height(61.dp)) {
        Box(
            Modifier.align(Alignment.TopCenter)
                .padding(top = 6.dp)
                .size(35.dp, 4.dp)
                .background(pal.muted.copy(.26f), CircleShape)
        )
        IconTap(
            if (nested) "ChevronLeft" else "X",
            if (nested) "返回" else "关闭",
            Modifier.align(Alignment.CenterStart).padding(start = 10.dp, top = 6.dp),
            ink = pal.tint,
        ) {
            s.pop()
        }
        Box(Modifier.align(Alignment.Center).padding(top = 6.dp, start = 63.dp, end = 63.dp)) {
            if (center != null) center() else T(title, 17, pal.ink, Semi)
        }
        if (onAction != null)
            FitLabel(
                action,
                16,
                pal.tint,
                Semi,
                Modifier.align(Alignment.CenterEnd)
                    .widthIn(max = 64.dp)
                    .padding(end = 8.dp, top = 6.dp)
                    .clip(round(13))
                    .hit(action) { onAction() }
                    .padding(12.dp),
            )
    }
}

@Composable
fun SheetPage(
    title: String,
    action: String = "",
    onAction: (() -> Unit)? = null,
    scroll: ScrollState = rememberScrollState(),
    content: @Composable ColumnScope.() -> Unit,
) {
    Column(Modifier.fillMaxSize()) {
        SheetHeader(title, action, onAction)
        Column(
            Modifier.fillMaxWidth().weight(1f).verticalScroll(scroll).padding(horizontal = 18.dp)
        ) {
            Gap(8)
            content()
            Gap(32)
        }
    }
}

@Composable
fun ChoiceScreen(spec: Choice) {
    val s = rz
    val route = LocalRoute.current
    var query by rememberPage("query") { mutableStateOf("") }
    val filtered =
        spec.list.filter {
            query.isBlank() ||
                it.contains(query.trim(), true) ||
                spec.show(it).contains(query.trim(), true) ||
                (spec.title == "选择币种" && currencyAliases(it).contains(query.trim(), true))
        }
    Column(Modifier.fillMaxSize()) {
        SheetHeader(spec.title)
        if (!spec.compact)
            Field(
                query,
                "搜索${spec.title}",
                Modifier.padding(horizontal = 16.dp, vertical = 6.dp),
                icon = "Search",
            ) {
                query = it
            }
        if (spec.tiles) {
            BoxWithConstraints(
                Modifier.weight(1f).padding(16.dp).clip(round(22)).background(pal.paper)
            ) {
                val columns =
                    when {
                        maxWidth >= 368.dp -> 5
                        maxWidth >= 302.dp -> 4
                        else -> 3
                    }
                LazyColumn(Modifier.fillMaxSize().padding(6.dp)) {
                    items(filtered.chunked(columns)) { line ->
                        Row {
                            for (k in line) Column(
                                Modifier.weight(1f)
                                    .clip(round(17))
                                    .background(
                                        if (k == spec.selected) pal.soft else Color.Transparent
                                    )
                                    .hit { s.completeSheet(route) { spec.pick(k) } }
                                    .padding(vertical = 10.dp, horizontal = 4.dp),
                                horizontalAlignment = Alignment.CenterHorizontally,
                            ) {
                                if (k.isBlank()) Glyph("LayoutGrid", 40, pal.tint) else Tile(k, 40)
                                Gap(6)
                                T(
                                    spec.show(k),
                                    13,
                                    if (k == spec.selected) pal.tint else pal.ink,
                                    Medium,
                                    align = TextAlign.Center,
                                    lines = 8,
                                )
                            }
                            repeat(columns - line.size) { Spacer(Modifier.weight(1f)) }
                        }
                    }
                    if (filtered.isEmpty()) item { Placeholder("没有匹配的内容", icon = "Search") }
                }
            }
        } else
            LazyColumn(Modifier.weight(1f).padding(16.dp).clip(round(22)).background(pal.paper)) {
                itemsIndexed(filtered) { i, key ->
                    if (i > 0) Line()
                    Row(
                        Modifier.fillMaxWidth()
                            .hit { s.completeSheet(route) { spec.pick(key) } }
                            .padding(horizontal = 17.dp)
                            .height(58.dp),
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        val mark = spec.mark(key)
                        if (mark.isNotEmpty()) {
                            Tile(mark, 32)
                            Space(12)
                        }
                        val price = spec.amount(key)
                        if (spec.title == "选择币种")
                            FitLabel(key, 16, pal.tint, Bold, Modifier.width(63.dp))
                        T(
                            if (spec.title == "选择币种") spec.show(key).removePrefix(key).trim()
                            else spec.show(key),
                            16,
                            if (key == spec.selected) pal.tint else pal.ink,
                            Medium,
                            Modifier.weight(1f),
                        )
                        if (price.isNotEmpty()) {
                            Space(6)
                            AmountText(
                                price,
                                14,
                                pal.muted,
                                Medium,
                                Modifier.weight(1.2f),
                                TextAlign.End,
                            )
                        }
                        if (key == spec.selected) Glyph("Check", 20, pal.tint)
                    }
                }
                if (filtered.isEmpty()) item { Placeholder("没有匹配的内容", icon = "Search") }
            }
    }
}

@Composable
private fun LayerBody(page: Route) {
    CompositionLocalProvider(LocalRoute provides page) {
        when (page.name) {
            "input" -> InputSheet(page.item as Input)
            "question" -> QuestionSheet(page.item as Question)
            "date" -> DateSheet(page.item as DatePick)
            "time" -> TimeSheet(page.item as TimePick)
            "entry" -> EntryScreen(page.item as Draft)
            "detail" -> BillDetail(page.key)
            "list" -> BillList(page.item as ListFilter)
            "choice" -> ChoiceScreen(page.item as Choice)
            "settings" -> SettingsScreen()
            "books" -> BooksScreen()
            "cardPrefs" -> CardSettings(page.key)
            "credit" -> CreditPage(page.key, page.item as? String)
            "reconcile" -> ReconcilePage(page.key)
            "due" -> TodayCredit()
            "account" -> AccountEditor(page.key)
            "accountInfo" -> AccountDetail(page.key)
            "accounts" -> AccountManager()
            "savingMove" -> SavingsPage(page.item as SavingMove)
            "goalForm" -> GoalEditor(page.item as SavingForm)
            "goals" -> GoalsScreen()
            "goal" -> GoalDetail(page.key)
            "trend" -> CategoryTrend(page.item as? ListFilter)
            "worth" -> WorthHistory(page.key)
            "trash" -> TrashScreen()
            "exchange" -> ExchangeScreen(page.key)
            "diff" -> DifferenceScreen(page.item as Difference)
            "import" -> ImportScreen(page.item as ImportReview)
            "voice" -> VoiceScreen()
            "ocr" -> OcrScreen()
            "categories" -> CategorySelector(page.item as CategoryPick)
            "covers" -> CoverScreen(page.item as CoverPick)
            "picture" -> PhotoScreen(page.key)
            "photos" -> PhotoGrid(page.item as PhotoDraft)
            "overview" -> OverviewScreen()
        }
    }
}
