package app.shizhang.pocketledger

import androidx.activity.compose.BackHandler
import androidx.activity.compose.LocalActivity
import androidx.compose.animation.*
import androidx.compose.animation.core.*
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.*
import androidx.compose.foundation.interaction.MutableInteractionSource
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
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.input.*
import androidx.compose.ui.text.style.*
import androidx.compose.ui.unit.*
import androidx.compose.ui.window.Dialog
import androidx.core.view.WindowCompat
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*

@Composable
fun RizhangRoot(s: RzState) {
    val book = s.book
    val dark =
        when (book.raw.str("theme")) {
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
            val focus = LocalFocusManager.current
            val navBar = WindowInsets.navigationBars.asPaddingValues().calculateBottomPadding()
            val inset = WindowInsets.statusBars.asPaddingValues().calculateTopPadding()
            val depth = s.stack.size
            val sheetAmount by
                animateFloatAsState(if (depth > 0) 1f else 0f, tween(230), label = "弹层")
            Box(Modifier.fillMaxSize().background(if (depth > 0) rgb(0x11151d) else colors.bg)) {
                Box(
                    Modifier.fillMaxSize()
                        .graphicsLayer {
                            scaleX = 1f - .045f * sheetAmount
                            scaleY = scaleX
                            transformOrigin = TransformOrigin(.5f, .04f)
                            shape = RoundedCornerShape((24 * sheetAmount).dp)
                            clip = sheetAmount > .01f
                        }
                        .background(colors.bg)
                        .padding(top = inset)
                ) {
                    when {
                        s.readError != null ->
                            Column(Modifier.align(Alignment.Center)) {
                                Placeholder("已暂停写入", s.readError!!, "ShieldCheck")
                            }
                        !s.loaded ->
                            CircularProgressIndicator(
                                Modifier.align(Alignment.Center),
                                color = colors.tint,
                            )
                        else -> {
                            when (s.tab) {
                                0 -> HomeScreen(false)
                                1 -> HomeScreen(true)
                                3 -> ReportScreen()
                                4 -> WalletScreen()
                            }
                            BottomBar(
                                Modifier.align(Alignment.BottomCenter)
                                    .padding(bottom = navBar + 9.dp)
                            )
                        }
                    }
                }
                if (depth > 0)
                    Box(
                        Modifier.fillMaxSize()
                            .background(Color.Black.copy(alpha = .3f * sheetAmount))
                            .clickable(remember { MutableInteractionSource() }, null) { s.pop() }
                    )
                s.stack.forEachIndexed { i, page ->
                    key(page.serial) {
                        val screen = remember(page.serial) { movableContentOf { LayerBody(page) } }
                        val position = remember { Animatable(1f) }
                        val under = (depth - i - 1).coerceAtMost(2)
                        val scale by animateFloatAsState(1f - under * .04f, label = "纵深")
                        LaunchedEffect(Unit) {
                            if (book.raw.optInt("androidMotion") == 2) position.snapTo(0f)
                            else position.animateTo(0f, spring(.89f, 480f))
                        }
                        val visibility =
                            if (under > 0) Modifier.clearAndSetSemantics {} else Modifier
                        Box(
                            Modifier.fillMaxSize()
                                .padding(top = inset + 12.dp)
                                .graphicsLayer {
                                    translationY =
                                        size.height * position.value - under * 10.dp.toPx()
                                    scaleX = scale
                                    scaleY = scale
                                    transformOrigin = TransformOrigin(.5f, 0f)
                                }
                                .clip(RoundedCornerShape(topStart = 28.dp, topEnd = 28.dp))
                                .background(colors.sheet)
                                .clickable(remember { MutableInteractionSource() }, null) {
                                    focus.clearFocus()
                                }
                                .then(visibility)
                                .navigationBarsPadding()
                                .imePadding()
                        ) {
                            screen()
                            if (under == 0 && position.value > .09f) {
                                // Ignore taps during the initial slide instead of
                                // forwarding them to controls on the prior page.
                                Box(
                                    Modifier.fillMaxSize().clickable(
                                        remember { MutableInteractionSource() },
                                        null,
                                    ) {}
                                )
                            }
                        }
                    }
                }
                if (s.busy)
                    Box(
                        Modifier.fillMaxSize().background(Color.Black.copy(.10f)).clickable(
                            remember { MutableInteractionSource() },
                            null,
                        ) {},
                        contentAlignment = Alignment.Center,
                    ) {
                        CircularProgressIndicator(Modifier.size(34.dp), color = colors.tint)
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
            s.input?.let { spec -> key(spec) { InputDialog(spec) } }
            s.question?.let { spec ->
                Dialog(onDismissRequest = { s.question = null }) {
                    CardBox {
                        Column(Modifier.padding(20.dp)) {
                            T(spec.title, 19, pal.ink, Bold, lines = 2)
                            Gap(9)
                            T(spec.detail, 15, pal.muted, lines = 8)
                            Gap(20)
                            Row {
                                CTA("取消", Modifier.weight(1f), secondary = true) {
                                    s.question = null
                                }
                                Space()
                                CTA(spec.action, Modifier.weight(1f), danger = spec.danger) {
                                    s.question = null
                                    spec.confirm()
                                }
                            }
                        }
                    }
                }
            }
            BackHandler(enabled = s.busy || depth > 0 || s.tab != 0) {
                if (!s.busy) {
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

@Composable
private fun InputDialog(spec: Input) {
    val s = rz
    var value by remember { mutableStateOf(spec.initial) }
    val confirmed = {
        s.input = null
        spec.save(value.trim())
    }
    Dialog(onDismissRequest = { s.input = null }) {
        CardBox {
            Column(Modifier.padding(18.dp)) {
                T(spec.title, 18, pal.ink, Bold, lines = 3)
                Gap()
                Field(
                    value,
                    spec.hint,
                    number = spec.numeric,
                    autofocus = true,
                    action = confirmed,
                ) {
                    value = it
                }
                Gap(16)
                Row {
                    CTA("取消", Modifier.weight(1f), secondary = true) { s.input = null }
                    Space()
                    CTA("确定", Modifier.weight(1f)) { confirmed() }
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
    onDate: ((LocalDate) -> Unit)? = null,
) {
    val s = rz
    val context = LocalContext.current
    Row(
        Modifier.fillMaxWidth().height(66.dp).padding(start = 20.dp, end = 14.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Row(
            Modifier.weight(1f)
                .then(
                    if (showDay)
                        Modifier.hit("选择日期") {
                            chooseDay(context, s.day) {
                                if (onDate != null) onDate(it) else s.day = it
                            }
                        }
                    else Modifier
                )
                .height(48.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            T(title, 25, pal.ink, Heavy, Modifier.weight(1f, false))
            if (showDay) {
                Space(3)
                Glyph("ChevronDown", 17)
            }
            if (showWeek) {
                Space(7)
                T("周" + "一二三四五六日"[s.day.dayOfWeek.value - 1], 14, pal.muted, Medium)
            }
        }
        if (showDay && s.day != LocalDate.now()) {
            Space()
            T(
                "今天",
                14,
                pal.tint,
                Medium,
                Modifier.hit("回到今天") {
                        if (onDate != null) onDate(LocalDate.now()) else s.day = LocalDate.now()
                    }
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
            if (s.stack.size > 1) "ChevronLeft" else "X",
            if (s.stack.size > 1) "返回" else "关闭",
            Modifier.align(Alignment.CenterStart).padding(start = 10.dp, top = 6.dp),
            ink = pal.tint,
        ) {
            s.pop()
        }
        Box(Modifier.align(Alignment.Center).padding(top = 6.dp, start = 63.dp, end = 63.dp)) {
            if (center != null) center() else T(title, 17, pal.ink, Semi)
        }
        if (onAction != null)
            T(
                action,
                16,
                pal.tint,
                Semi,
                Modifier.align(Alignment.CenterEnd)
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
    var query by remember { mutableStateOf("") }
    val filtered =
        spec.list.filter {
            query.isBlank() || it.contains(query, true) || spec.show(it).contains(query, true)
        }
    Column(Modifier.fillMaxSize()) {
        SheetHeader(spec.title)
        if (spec.list.size > 7)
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
                        .hit {
                            s.pop()
                            spec.pick(key)
                        }
                        .padding(horizontal = 17.dp)
                        .height(58.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    val mark = spec.mark(key)
                    if (mark.isNotEmpty()) {
                        Tile(mark, 32)
                        Space(12)
                    }
                    T(
                        spec.show(key),
                        16,
                        if (key == spec.selected) pal.tint else pal.ink,
                        Medium,
                        Modifier.weight(1f),
                    )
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
