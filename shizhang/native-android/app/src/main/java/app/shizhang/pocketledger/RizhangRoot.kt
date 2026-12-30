package app.shizhang.pocketledger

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
internal fun rememberPalette(s: RzState, dark: Boolean, elevated: Boolean = false): Palette {
    val keys by remember(s) {
        derivedStateOf(structuralEqualityPolicy()) {
            val raw = s.book.raw
            Triple(raw.optInt("tint"), raw.optInt("hue"), raw.flag("greenOut"))
        }
    }
    return remember(dark, keys, elevated) { Palette(dark, s.book, elevated) }
}

@Composable
fun RizhangRoot(s: RzState) {
    val theme by remember(s) {
        derivedStateOf { if (s.loaded) s.book.raw.str("theme") else s.launchTheme }
    }
    val dark =
        when (theme) {
            "dark" -> true
            "light" -> false
            else -> isSystemInDarkTheme()
        }
    val colors = rememberPalette(s, dark)
    val view = LocalView.current
    val window = requireNotNull(LocalActivity.current).window
    LaunchedEffect(window, view, dark) {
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
    val material = remember(colors) {
        (if (dark) darkColorScheme() else lightColorScheme()).copy(
            primary = colors.tint,
            onPrimary = colors.onTint,
            background = colors.bg,
            surface = colors.paper,
            onSurface = colors.ink,
        )
    }
    CompositionLocalProvider(LocalLedger provides s, LocalInk provides colors) {
        MaterialTheme(colorScheme = material) {
            CompositionLocalProvider(
                LocalIndication provides remember(dark, level) { LedgerPress(dark, level) },
                LocalMotion provides level,
                LocalOverscrollFactory provides remember(level) { ElasticOverscroll(level) },
                LocalTextSelectionColors provides
                    TextSelectionColors(colors.tint, colors.tint.copy(.25f)),
            ) {
                val focus = LocalFocusManager.current
                val navBar = WindowInsets.navigationBars.asPaddingValues().calculateBottomPadding()
                val inset = WindowInsets.statusBars.asPaddingValues().calculateTopPadding()
                val depth = s.stack.size
                val layers = s.navigation.layers
                val sheets = s.sheets.layers.filterNot { it.pushed }
                val pages = s.navigation.current.layers.toList()
                val top = layers.lastOrNull()
                LaunchedEffect(top?.serial, top?.closing) { focus.clearFocus(force = true) }
                layers.forEach { page -> key(page.serial) { DriveSheet(s, page, level) } }
                Box(Modifier.fillMaxSize().routeTouches(s).background(Color.Black)) {
                    Box(
                        Modifier.fillMaxSize()
                            .then(if (sheets.isNotEmpty() || s.busy) Modifier.clearAndSetSemantics {} else Modifier)
                            .presenter(sheets, colors, level.full)
                            .background(colors.bg)
                    ) {
                        when {
                            s.readError != null -> Column(Modifier.align(Alignment.Center)) {
                                Placeholder("已暂停写入", s.readError!!, "ShieldCheck")
                            }
                            !s.loaded -> BusyMark(Modifier.align(Alignment.Center).size(32.dp))
                            else -> key(s.active, s.tabSession) {
                                val tabs = rememberSaveableStateHolder()
                                tabs.SaveableStateProvider(s.tab.id) {
                                    NavigationHost(s, pages) {
                                        Box(Modifier.fillMaxSize().padding(top = inset)) {
                                            when (s.tab) {
                                                RizhangTab.Ledger -> LedgerTabs()
                                                RizhangTab.Report -> ReportScreen()
                                                RizhangTab.Wallet -> WalletScreen()
                                                RizhangTab.Settings -> SettingsScreen()
                                                RizhangTab.Compose -> error("Action has no root")
                                            }
                                        }
                                    }
                                }
                                val bar = Modifier.align(Alignment.BottomCenter)
                                    .graphicsLayer {
                                        val p = pages.maxOfOrNull { it.progress } ?: 0f
                                        translationY = if (level.full) p * size.height else 0f
                                        alpha = 1f - p
                                    }
                                    .then(if (pages.isNotEmpty()) Modifier.clearAndSetSemantics {} else Modifier)
                                if (s.tab == RizhangTab.Wallet && s.drop != WalletDrop.Idle)
                                    WalletDropBar(s.drop, bar.padding(horizontal = 14.dp).padding(bottom = maxOf(10.dp, navBar) + 7.dp)
                                        .graphicsLayer { alpha = 1 - phase(s.removal?.progress ?: 0f, .55f, .98f) })
                                else BottomBar(bar.padding(bottom = navBar + 9.dp))
                            }
                        }
                    }
                    SheetHost(s, sheets, inset)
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
                    s.arrival?.let { WalletArrivalOverlay(it) }
                    s.removal?.let { WalletDustOverlay(it) }
                    if (s.arrival == null && s.removal == null && s.drop == WalletDrop.Idle) {
                        s.banner?.let { message ->
                            if (message.removedCard != null) {
                                LaunchedEffect(message.id, s.tab) {
                                    if (s.tab == RizhangTab.Wallet) delay(5000)
                                    if (s.banner === message) s.banner = null
                                }
                            } else if (layers.none { it.closing && it.deletedBill != null }) key(message.id) {
                                OperationResult(message, Modifier.align(Alignment.BottomCenter)
                                    .navigationBarsPadding().imePadding()
                                    .padding(bottom = if (depth > 0) 24.dp else 91.dp)
                                    .padding(horizontal = 16.dp))
                            }
                        }
                    }
                }
                SystemReturn(s)
                LaunchedEffect(s.foreground, s.loaded, s.pendingRoute, s.busy) {
                    if (s.foreground && s.loaded && !s.busy && s.pendingRoute.isNotBlank()) {
                        when (val link = s.pendingRoute) {
                            "entry" -> s.entry()
                            "ocr",
                            "voice" -> {
                        val editor = s.stack.lastOrNull { it.name == "entry" }
                        if (editor == null) s.open(link)
                        else if (editor === s.stack.lastOrNull() && editor.entryForm.canCapture && !editor.entryForm.scan.reading) {
                            val form = editor.entryForm
                            s.open(link, item = CaptureUnit(form.currency, form.quote))
                        }
                    }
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
    val position by animateFloatAsState(
        s.tab.ordinal.toFloat(), motion.spec(Motion.settle), label = "浮动指示器"
    )
    BoxWithConstraints(
        modifier.padding(horizontal = Design.inset).fillMaxWidth().height(66.dp)
            .glass(CircleShape, 14).padding(5.dp)
    ) {
        val unit = maxWidth / RizhangTab.entries.size
        Box(
            Modifier.offset { IntOffset((unit * position).roundToPx(), 0) }
                .width(unit).fillMaxHeight().clip(CircleShape).background(pal.soft)
        )
        Row(Modifier.fillMaxSize(), verticalAlignment = Alignment.CenterVertically) {
            RizhangTab.entries.forEach { tab ->
                val selected = tab == s.tab
                val ink = if (tab.action || selected) pal.tint else pal.ink
                Column(
                    Modifier.weight(1f).fillMaxHeight().clip(CircleShape)
                        .semantics { if (!tab.action) this.selected = selected }
                        .hit(tab.title, pulse = if (tab.action) Pulse.Light else Pulse.Select,
                            style = PressStyle.Glass) { s.selectTab(tab) },
                    horizontalAlignment = Alignment.CenterHorizontally,
                    verticalArrangement = Arrangement.Center,
                ) {
                    TabSymbol(tab, ink)
                    if (!tab.action) T(tab.title, Design.micro, ink, Semi)
                }
            }
        }
    }
}

@Composable
internal fun TabSymbol(tab: RizhangTab, ink: Color, size: Int = tab.iconSize) {
    val onTint = pal.onTint
    if (tab == RizhangTab.Settings) {
        Glyph("Settings", size, ink)
        return
    }
    Canvas(Modifier.size(size.dp).semantics { if (tab.action) contentDescription = tab.title }) {
        val u = this.size.width / 24f
        val stroke = Stroke(2f * u, cap = StrokeCap.Round, join = StrokeJoin.Round)
        fun outline(x: Float, y: Float, w: Float, h: Float, r: Float) =
            drawRoundRect(ink, Offset(x*u, y*u), Size(w*u, h*u), CornerRadius(r*u), stroke)
        fun line(x: Float, y: Float, end: Float) =
            drawLine(ink, Offset(x*u, y*u), Offset(end*u, y*u), 1.75f*u, StrokeCap.Round)
        when (tab) {
            RizhangTab.Ledger -> {
                outline(1f, 3.5f, 22f, 17f, 3f)
                for (y in listOf(8f, 12f, 16f)) {
                    drawCircle(ink, 1.05f*u, Offset(5.5f*u, y*u))
                    line(9f, y, 18.5f)
                }
            }
            RizhangTab.Report -> listOf(8f, 19f, 13f).forEachIndexed { i, height ->
                outline(2f + 7.5f*i, 21.5f-height, 5f, height, 1.25f)
            }
            RizhangTab.Compose -> {
                drawCircle(ink)
                drawLine(onTint, Offset(6.5f*u, center.y), Offset(17.5f*u, center.y), 2.2f*u, StrokeCap.Round)
                drawLine(onTint, Offset(center.x, 6.5f*u), Offset(center.x, 17.5f*u), 2.2f*u, StrokeCap.Round)
            }
            RizhangTab.Wallet -> {
                outline(1f, 4f, 22f, 16f, 3f)
                line(2f, 9f, 22f)
                line(5f, 15f, 10f)
            }
            RizhangTab.Settings -> Unit
        }
    }
}

@Composable
internal fun GlassAction(label: String, click: () -> Unit, icon: @Composable () -> Unit) {
    Box(Modifier.size(Design.action).hit(label, pulse = Pulse.Light, style = PressStyle.Glass, click = click)
        .glass(), contentAlignment = Alignment.Center) { icon() }
}

@Composable
fun Header(title: String, showWeek: Boolean, shownDay: LocalDate?) {
    val s = rz
    val date = shownDay ?: s.day
    BoxWithConstraints(Modifier.fillMaxWidth().height(Design.header).padding(horizontal = Design.inset)) {
        val room = maxWidth - Design.actionStep - Design.action - 6.dp
        val today = if (!showWeek || date == LocalDate.now()) 0.dp else if (room >= 204.dp) 70.dp else 44.dp
        val week = if (showWeek && room - today >= 170.dp) 36.dp else 0.dp
        Row(Modifier.fillMaxSize(), verticalAlignment = Alignment.CenterVertically) {
            Row(
                Modifier.widthIn(max = (room - week - today).coerceAtLeast(1.dp)).height(48.dp)
                    .hit(if (showWeek) "选择日期" else "选择月份") {
                        s.chooseDay(date, home = true) { s.day = it }
                    },
                verticalAlignment = Alignment.CenterVertically,
            ) {
                FitLabel(title, Design.title, pal.ink, Heavy, Modifier.weight(1f, false))
                Space(3)
                Glyph("ChevronDown", 13)
                Space(6)
            }
            if (week > 0.dp) FitLabel(
                "周" + "一二三四五六日"[date.dayOfWeek.value - 1],
                14, pal.muted, Medium, Modifier.width(week),
            )
            if (today > 0.dp) FitLabel(
                if (today < 70.dp) "今天" else "回到今天", 14, pal.tint, Medium,
                Modifier.width(today).height(Design.action)
                    .hit("回到今天", style = PressStyle.Key) { s.day = LocalDate.now() },
                TextAlign.Center,
            )
            Spacer(Modifier.weight(1f))
            GlassAction(if (s.calendar) "按日查看" else "查看月历", {
                if (s.calendar) s.tickets.filter = "全部"
                else s.tickets.selectForMonth(s.book, s.day)
                s.calendar = !s.calendar
            }) {
                if (s.calendar) TabSymbol(RizhangTab.Ledger, pal.ink, 18)
                else Glyph("Calendar", 18)
            }
            Spacer(Modifier.width(Design.actionStep - Design.action))
            GlassAction("搜索", { s.open("list", item = ListFilter("搜索账单")) }) { Glyph("Search", 18) }
        }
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
    val nested = LocalRoute.current.pushed
    Box(Modifier.fillMaxWidth().height(Design.navHeader)) {
        if (!nested) Box(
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
            size = Design.lead,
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
                    .widthIn(max = if (action.length > 3) 114.dp else 64.dp)
                    .padding(end = 8.dp, top = 6.dp)
                    .clip(round(13))
                    .hit(action, style = PressStyle.Key) { onAction() }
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
            Modifier.fillMaxWidth().weight(1f).verticalScroll(scroll).padding(horizontal = Design.inset)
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
        SheetHeader(spec.title.substringBefore('\n'))
        if ('\n' in spec.title) T(spec.title.substringAfter('\n'), 14, pal.muted, Medium,
            Modifier.fillMaxWidth().padding(horizontal = Design.inset), TextAlign.Center, lines = 6)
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
                            .alpha(if (spec.enabled(key)) 1f else .4f)
                                .hit(enabled = spec.enabled(key)) { s.completeSheet(route) { spec.pick(key) } }
                            .padding(horizontal = 17.dp)
                            .height(Design.form),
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
internal fun LayerBody(page: Route) {
    CompositionLocalProvider(LocalRoute provides page, LocalReturnPage provides page) {
        when (page.name) {
            "input" -> InputSheet(page.item as Input)
            "question" -> QuestionSheet(page.item as Question)
            "date" -> DateSheet(page.item as DatePick)
            "time" -> TimeSheet(page.item as TimePick)
            "entry" -> EntryScreen()
        "banks" -> BankPicker(page.item as BankPick)
            "detail" -> BillDetail(page.key)
            "list" -> BillList(page.item as ListFilter)
            "choice" -> ChoiceScreen(page.item as Choice)
            "books" -> BooksScreen()
            "appearance" -> SheetPage("外观与动效") { AppearanceControls(true) }
            "categorySettings" -> CategorySettings()
            "manageCategories" -> CategorySelector(page.item as CategoryPick, settings = true)
            "widgets" -> SheetPage("小组件") {
                CardBox {
                    T("日账 · 随手记", 17, pal.ink, Semi, Modifier.padding(16.dp))
                    Hint("长按桌面空白处，找到小组件或桌面工具，搜索「日账」。支持查看今日支出和预算，拉宽后可直接打开截图和语音记账。锁屏入口由系统决定。")
                }
            }
            "cardPrefs" -> CardSettings(page.key)
            "credit" -> CreditPage(page.key, page.item as? String)
            "reconcile" -> ReconcilePage(page.key)
            "due" -> TodayCredit()
            "account" -> AccountEditor(page.key)
            "accountInfo" -> AccountDetail(page.key)
            "accounts" -> AccountManager()
            "savingAmount" -> SavingsAmountSheet(page.item as SavingsPart)
            "savingMove" -> SavingsPage(page.item as SavingMove)
            "goalForm" -> GoalEditor(page.item as SavingForm)
            "goals" -> GoalsScreen()
            "goal" -> GoalDetail(page.key)
            "trend" -> CategoryTrend(page.item as? ListFilter)
            "worth" -> WorthHistory(page.key)
            "trash" -> TrashScreen()
            "removedAccounts" -> RemovedAccountsScreen()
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
