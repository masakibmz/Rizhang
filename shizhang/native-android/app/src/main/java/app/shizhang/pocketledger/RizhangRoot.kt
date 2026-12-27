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
                                val sheetAmount = s.sheets.coverage
                                scaleX = 1f - .041f * sheetAmount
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
                                    tabs.SaveableStateProvider(s.tab) {
                                        when (s.tab) {
                                            0 -> HomeScreen(false)
                                            1 -> HomeScreen(true)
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
                            val motion = book.raw.optInt("androidMotion")
                            LaunchedEffect(page.closing, motion) {
                                val end = if (page.closing) 0f else 1f
                                val ms =
                                    when (motion) {
                                        2 -> 0
                                        1 -> 120
                                        else -> 230
                                    }
                                val duration = (ms * abs(end - page.progress)).roundToInt()
                                if (duration > 0)
                                    animate(page.progress, end, animationSpec = tween(duration)) {
                                        value,
                                        _ ->
                                        page.progress = value
                                    }
                                page.progress = end
                                if (end == 0f) s.sheets.finish(page)
                            }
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
                                    else -> Modifier.fillMaxHeight()
                                }
                            Box(
                                Modifier.align(Alignment.BottomCenter)
                                    .fillMaxWidth()
                                    .padding(top = inset + 12.dp)
                                    .onGloballyPositioned { page.topY = it.positionInRoot().y }
                                    .graphicsLayer {
                                        var under = 0f
                                        for (j in i + 1 until layers.size) under +=
                                            layers[j].progress
                                        under = under.coerceAtMost(2f)
                                        translationY =
                                            size.height * (1f - page.progress) -
                                                under * 10.dp.toPx()
                                        scaleX = 1f - under * .04f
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
                            ) {
                                LayerBody(page)
                            }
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
                        LaunchedEffect(message.id) {
                            if (message.undo != null && !book.raw.flag("muteSaveFeedback")) {
                                view.performHapticFeedback(
                                    android.view.HapticFeedbackConstants.VIRTUAL_KEY
                                )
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
                                .background(colors.ink, round(22))
                                .padding(horizontal = 18.dp, vertical = 12.dp),
                            verticalAlignment = Alignment.CenterVertically,
                        ) {
                            T(
                                message.text,
                                14,
                                colors.paper,
                                Semi,
                                Modifier.weight(1f, false),
                                lines = 3,
                            )
                            message.undo?.let { undo ->
                                Space(18)
                                T(
                                    "撤销",
                                    15,
                                    colors.paper,
                                    Bold,
                                    Modifier.hit {
                                        s.banner = null
                                        undo()
                                    },
                                )
                            }
                        }
                    }
                }
                BackHandler(enabled = s.busy || layers.isNotEmpty() || s.tab != 0) {
                    if (!s.busy && top?.closing != true) {
                        if (depth > 0) s.pop() else s.tab = 0
                    }
                }
                LaunchedEffect(s.loaded, s.pendingRoute, s.busy) {
                    if (s.loaded && !s.busy && s.pendingRoute.isNotBlank()) {
                        when (val link = s.pendingRoute) {
                            "entry" -> s.entry()
                            "ocr",
                            "voice" -> s.open(link)
                        }
                        s.pendingRoute = ""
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
    val position by animateFloatAsState(s.tab.toFloat(), spring(.82f, 460f), label = "浮动指示器")
    BoxWithConstraints(
        modifier
            .padding(horizontal = 19.dp)
            .fillMaxWidth()
            .height(66.dp)
            .shadow(
                14.dp,
                CircleShape,
                spotColor = pal.ink.copy(.26f),
                ambientColor = pal.ink.copy(.13f),
            )
            .clip(CircleShape)
            .background(pal.floating.copy(.96f))
            .border(.8.dp, Color.White.copy(if (pal.dark) .14f else .86f), CircleShape)
            .padding(5.dp)
    ) {
        val unit = maxWidth / 5
        Box(
            Modifier.offset { IntOffset((unit * position).roundToPx(), 0) }
                .width(unit)
                .fillMaxHeight()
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
                                s.tab = i
                                s.banner = null
                            }
                        },
                    contentAlignment = Alignment.Center,
                ) {
                    if (i == 2)
                        Box(
                            Modifier.size(37.dp).background(pal.tint, CircleShape),
                            contentAlignment = Alignment.Center,
                        ) {
                            Glyph(name, 25, pal.onTint, description = labels[i])
                        }
                    else
                        Glyph(
                            name,
                            25,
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
    onDate: ((LocalDate) -> Unit)? = null,
) {
    val s = rz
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
                                        applyDate(s.day.withYear(it.toInt()))
                                    }
                                )
                            } else {
                                s.chooseDay(s.day, home = true, done = applyDate)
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
                    "周" + "一二三四五六日"[s.day.dayOfWeek.value - 1],
                    14,
                    pal.muted,
                    Medium,
                    Modifier.widthIn(max = 36.dp),
                )
            }
        }
        if (showDay && s.day != LocalDate.now()) {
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
        IconTap("Search", "搜索账单", size = 23) { s.open("list", item = ListFilter("搜索账单")) }
        Space(9)
        IconTap("Settings", "设置", size = 23) { s.open("settings") }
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
    var drag by remember { mutableFloatStateOf(0f) }
    val nested = LocalRoute.current !== s.sheets.layers.firstOrNull()
    Box(
        Modifier.fillMaxWidth().height(61.dp).pointerInput(Unit) {
            detectVerticalDragGestures(
                onDragStart = { drag = 0f },
                onDragEnd = { if (drag > 48.dp.toPx()) s.pop() },
            ) { change, dy ->
                change.consume()
                drag += dy
            }
        }
    ) {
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
    content: @Composable ColumnScope.() -> Unit,
) {
    Column(Modifier.fillMaxSize()) {
        SheetHeader(title, action, onAction)
        Column(
            Modifier.fillMaxWidth()
                .weight(1f)
                .verticalScroll(rememberScrollState())
                .padding(horizontal = 18.dp)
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
            query.isBlank() || it.contains(query, true) || spec.show(it).contains(query, true)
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
                    T(
                        spec.show(key),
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
            "account" -> AccountEditor(page.key)
            "accountInfo" -> AccountDetail(page.key)
            "accounts" -> AccountManager()
            "goals" -> GoalsScreen()
            "goal" -> GoalDetail(page.key)
            "trend" -> CategoryTrend(page.item as? ListFilter)
            "worth" -> WorthHistory(page.key)
            "trash" -> TrashScreen()
            "exchange" -> ExchangeScreen(page.key)
            "import" -> ImportScreen(page.item as ImportReview)
            "voice" -> VoiceScreen()
            "ocr" -> OcrScreen()
            "categories" -> CategorySelector(page.item as CategoryPick)
            "covers" -> CoverScreen(page.item as CoverPick)
            "picture" -> PhotoScreen(page.key)
            "overview" -> OverviewScreen()
        }
    }
}
