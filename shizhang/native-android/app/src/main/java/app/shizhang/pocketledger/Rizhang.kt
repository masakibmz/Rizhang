package app.shizhang.pocketledger

import android.app.Application
import android.content.Context
import android.content.Intent
import android.media.AudioAttributes
import android.media.SoundPool
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.runtime.*
import androidx.core.content.edit
import java.io.File
import java.time.LocalDate
import kotlinx.coroutines.*
import org.json.JSONObject

class Rizhang : Application() {
    val ledger by lazy { RzState(this) }
}

class MainActivity : ComponentActivity() {
    private val state
        get() = (application as Rizhang).ledger

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        if (savedInstanceState == null) state.receive(intent, launching = true)
        setContent { RizhangRoot(state) }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        setIntent(intent)
        state.receive(intent)
    }

    override fun onResume() {
        super.onResume()
        state.foreground = true
    }

    override fun onPause() {
        state.foreground = false
        state.sounds.stop()
        super.onPause()
    }
}

internal fun launchRoute(url: String?, launcher: Boolean, entryOnLaunch: Boolean): String? =
    when (val link = url?.removeSuffix("/")?.lowercase()) {
        "shizhang://entry", "shizhang://voice", "shizhang://ocr" -> link.substringAfter("://")
        null -> if (launcher && entryOnLaunch) "entry" else null
        else -> null
    }

class Effects(private val context: Context) {
    private var pool: SoundPool? = null
    private var ids = IntArray(4)
    private var channel = 0
    private val ready = mutableSetOf<Int>()
    private var waiting: Pair<Int, Float>? = null

    private fun engine(): SoundPool {
        val engine =
            pool
                ?: SoundPool.Builder()
                    .setMaxStreams(3)
                    .setAudioAttributes(
                        AudioAttributes.Builder()
                            .setUsage(AudioAttributes.USAGE_ASSISTANCE_SONIFICATION)
                            .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                            .build()
                    )
                    .build()
                    .also { sound ->
                        sound.setOnLoadCompleteListener { sp, id, status ->
                            if (status == 0) {
                                ready.add(id)
                                waiting?.let {
                                    if (it.first == id) {
                                        channel = sp.play(id, it.second, it.second, 1, 0, 1f)
                                        waiting = null
                                    }
                                }
                            }
                        }
                        ids =
                            intArrayOf(
                                    R.raw.rz_01_record,
                                    R.raw.rz_02_save,
                                    R.raw.rz_03_card,
                                    R.raw.rz_04_remove,
                                )
                                .map { sound.load(context, it, 1) }
                                .toIntArray()
                        pool = sound
                    }
        return engine
    }

    fun prepare(book: Book) {
        if (!book.muted) engine()
    }

    fun play(index: Int, book: Book, preview: Boolean = false) {
        if (!preview && book.muted) return
        val level = book.raw.optInt("effectVolume", 85).coerceIn(0, 100) / 100f
        if (level == 0f) return
        val engine = engine()
        val id = ids[index]
        val gain = level * level
        if (id in ready) channel = engine.play(id, gain, gain, 1, 0, 1f) else waiting = id to gain
    }

    fun stop() {
        waiting = null
        pool?.stop(channel)
        pool?.autoPause()
    }
}

// Keep the state of each editor with that particular draft. Nested pickers
// return into the same state even if the host activity has been recreated.
data class Route(
    val name: String,
    val key: String = "",
    val item: Any? = null,
    val serial: String = uuid(),
) {
    var closing by mutableStateOf(false)
    var deletedBill by mutableStateOf<Bill?>(null)
    var progress by mutableFloatStateOf(0f)
    var topY by mutableFloatStateOf(0f)
    var pushed = false
    var host: Route? = null
    var horizontal by mutableStateOf(false)
    var recordReturning by mutableStateOf(false)
    var revision by mutableIntStateOf(0)
    var tracking by mutableStateOf(false)
    var expanded by mutableStateOf(false)
    var reversible = false
    var panelHeight = 1f
    var releaseSpeed = 0f
    var excludedAt = -1L
    var edgeAllowed = false
    var zoomed = false
    private val values = mutableMapOf<String, Any>()

    @Suppress("UNCHECKED_CAST")
    fun <T : Any> retain(key: String, init: () -> T): T = values.getOrPut(key, init) as T
}

val LocalRoute = staticCompositionLocalOf<Route> { error("Missing editor") }

@Composable
fun <T : Any> rememberPage(key: String, init: () -> T): T = LocalRoute.current.retain(key, init)

data class Draft(val row: Bill = Bill(), val edit: Boolean = false, val source: String = "",
    val repeating: Boolean = false, val suggestion: PaymentSuggestion? = null)

data class Choice(
    val title: String,
    val list: List<String>,
    val selected: String = "",
    val show: (String) -> String = { it },
    val mark: (String) -> String = { "" },
    val amount: (String) -> String = { "" },
    val tiles: Boolean = false,
    val enabled: (String) -> Boolean = { true },
    val pick: (String) -> Unit,
)

data class Input(
    val title: String,
    val initial: String = "",
    val hint: String = "",
    val numeric: Boolean = false,
    val save: (String) -> Unit,
)

data class Question(
    val title: String,
    val detail: String,
    val action: String = "确定",
    val danger: Boolean = false,
    val confirm: () -> Unit,
)

data class ListFilter(
    val title: String,
    val ids: Set<String>? = null,
    val query: String = "",
    val parent: String = "",
    val income: Boolean = false,
    val include: ((Bill) -> Boolean)? = null,
) {
    fun contains(row: Bill) = include?.invoke(row) ?: (ids == null || row.id in ids)
}

data class Banner(
    val text: String, val undo: (() -> Unit)? = null, val id: String = uuid(),
    val receipt: Bill? = null, val removedCard: String? = null,
)

class RzState(val app: Application) {
    val files = BookFiles(File(app.noBackupFilesDir, "Shizhang"), clearPreferences = { id ->
        val local = app.getSharedPreferences("appearance", Context.MODE_PRIVATE)
        val transfer = app.getSharedPreferences("transfer", Context.MODE_PRIVATE)
        val unit = local.getString("entryUnit:$id", null)
        val sender = transfer.getString("sender.$id", null)
        val cursor = if (transfer.contains("cursor.$id")) transfer.getLong("cursor.$id", -1) else null
        try {
            check(local.edit().remove("entryUnit:$id").commit())
            check(transfer.edit().remove("cursor.$id").remove("sender.$id").commit())
        } catch (e: Exception) {
            local.edit().putString("entryUnit:$id", unit).commit()
            val undo = transfer.edit().putString("sender.$id", sender)
            if (cursor != null) undo.putLong("cursor.$id", cursor)
            undo.commit()
            throw e
        }
    })
    val art = Artwork(app)
    val sounds = Effects(app)
    val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
    var library by mutableStateOf(JSONObject())
    internal val banks by derivedStateOf { BankCatalog(library) }
    var book by mutableStateOf(Book(newBook()))
    var active by mutableStateOf("default")
    var books by mutableStateOf<List<LocalBook>>(emptyList(), referentialEqualityPolicy())
    var day by mutableStateOf(LocalDate.now())
    val navigation = NavigationStack()
    val tab get() = navigation.tab
    var calendar by mutableStateOf(false)
    val ledgerMode get() = if (calendar) 1 else 0
    fun selectTab(destination: RizhangTab) {
        banner = null
        if (!navigation.select(destination) && sheets.active.isEmpty()) entry()
    }
    var loaded by mutableStateOf(false)
    var busy by mutableStateOf(false)
    var readError by mutableStateOf<String?>(null)
    var banner by mutableStateOf<Banner?>(null)
    var foreground by mutableStateOf(false)
    var tickets by mutableStateOf(TicketSelection())
        private set

    var tabSession by mutableIntStateOf(0)
        private set

    var newCard by mutableStateOf("")
    internal var arrival by mutableStateOf<WalletArrival?>(null)
    internal var drop by mutableStateOf(WalletDrop.Idle)
    internal var removal by mutableStateOf<WalletDust?>(null)
    var pendingRoute by mutableStateOf("")
    val sheets get() = navigation.sheets
    val stack get() = navigation.active

    private val appearance = app.getSharedPreferences("appearance", Context.MODE_PRIVATE)

    internal val calendarDisplay = CalendarDisplay(appearance)

    var entryOnLaunch by mutableStateOf(appearance.getBoolean("entryOnLaunch", true))
        private set

    fun updateEntryOnLaunch(enabled: Boolean) {
        entryOnLaunch = enabled
        appearance.edit { putBoolean("entryOnLaunch", enabled) }
        say(if (enabled) "下次启动将直接记一笔" else "下次启动将显示账单")
    }

    val entryUnit: String
        get() = appearance.getString("entryUnit:$active", BASE) ?: BASE

    internal fun hintSeen(hint: SwipeHint) = appearance.getBoolean(hint.key, false)

    internal fun markHintSeen(hint: SwipeHint) {
        appearance.edit { putBoolean(hint.key, true) }
    }

    var preferredMotion by mutableIntStateOf(appearance.getInt("movement", -1))
        private set

    fun setMotion(level: Int) {
        preferredMotion = level.coerceIn(0, 2)
        appearance.edit { putInt("movement", preferredMotion) }
    }

    val launchTheme = appearance.getString("theme", "auto")
    private var lastDate = LocalDate.now()
    private var archiving = false
    val bookTitle
        get() = books.firstOrNull { it.id == active }?.name.orEmpty()

    init {
        scope.launch {
            try {
                val result =
                    withContext(Dispatchers.IO) {
                        val lib =
                            app.assets.open("RZLibrary.json").bufferedReader().use {
                                JSONObject(it.readText())
                            }
                        lib to files.open()
                    }
                library = result.first
                publish(result.second)
                loaded = true
            } catch (e: Exception) {
                readError = e.message ?: "账本暂时无法打开。请勿卸载应用。"
            }
        }
    }

    fun receive(intent: Intent?, launching: Boolean = false) {
        // The launcher can also deliver a new intent when returning to an existing draft.
        val launcher = launching && intent?.action == Intent.ACTION_MAIN && stack.isEmpty()
        pendingRoute = launchRoute(intent?.dataString, launcher, entryOnLaunch) ?: return
    }

    fun open(name: String, key: String = "", item: Any? = null) {
        if (!busy) {
            banner = null
            navigation.open(Route(name, key, item))
        }
    }

    fun pop() {
        if (!busy) navigation.pop()
    }

    fun closeAll() {
        sheets.closeAll()
        navigation.current.reset()
    }

    fun choose(choice: Choice) = open("choice", item = choice)

    fun prompt(
        title: String,
        initial: String = "",
        hint: String = "",
        numeric: Boolean = false,
        save: (String) -> Unit,
    ) = open("input", item = Input(title, initial, hint, numeric, save))

    fun ask(
        title: String,
        detail: String,
        action: String = "确定",
        danger: Boolean = false,
        confirm: () -> Unit,
    ) = open("question", item = Question(title, detail, action, danger, confirm))

    fun entry(draft: Draft? = null) {
        val r = draft ?: Draft(Bill(from = book.suggested("支出", "餐饮", ""), currency = entryUnit))
        open("entry", item = r)
    }

    fun say(text: String) {
        banner = Banner(text)
    }

    fun error(t: Throwable) {
        val message =
            if (t is IllegalArgumentException || t is IllegalStateException) t.message else null
        say(
            message?.takeIf { it.length < 90 && it.any { c -> c.code > 255 } }
                ?: "操作未完成，请核对内容和本机空间。"
        )
    }

    @OptIn(ExperimentalCoroutinesApi::class)
    private val widgetUpdates = Dispatchers.IO.limitedParallelism(1)

    private fun publish(next: Book) {
        val theme = next.raw.str("theme")
        if (appearance.getString("theme", "auto") != theme)
            appearance.edit { putString("theme", theme) }
        book = next
        books = files.books
        active = files.active
        if (preferredMotion < 0) setMotion(next.raw.optInt("androidMotion"))
        if (next.muted) sounds.stop() else sounds.prepare(next)
        // Binder calls and month aggregation must not stall a closing sheet.
        scope.launch(widgetUpdates) { runCatching { TodayWidget.refresh(app, next) } }
    }

    fun <T> runJob(job: () -> T, done: (T) -> Unit) {
        if (busy || readError != null) return
        busy = true
        scope.launch {
            try {
                val result = withContext(Dispatchers.IO) { job() }
                busy = false
                done(result)
            } catch (e: Exception) {
                busy = false
                if (files.recoveryRequired) readError = e.message
                error(e)
            }
        }
    }

    fun change(
        message: String = "",
        back: Boolean = false,
        undoable: Boolean = false,
        receipt: Bill? = null,
        removedCard: String? = null,
        pictures: Map<String, ByteArray> = emptyMap(),
        after: () -> Unit = {},
        transform: Book.() -> JSONObject,
    ) {
        val prior = book
        val dateBefore = day
        runJob({
            check(files.current === prior) { "账本已变化，请重新操作" }
            files.publishEntry(prior.transform(), pictures)
        }) { published ->
            publish(published)
            if (back) pop()
            after()
            if (message.isNotEmpty()) {
                banner =
                    Banner(
                        message,
                        if (!undoable) null
                        else
                            ({
                                if (book !== published) say("已发生其他更改，无法撤销")
                                else
                                    change(
                                        if (prior.removed != published.removed) "" else "已撤销",
                                        after = {
                                            if (prior.removed == published.removed) {
                                                day = dateBefore
                                                tickets.dayId = ""
                                            }
                                        },
                                    ) undo@{
                                        if (prior.removed != published.removed)
                                            return@undo restoreWalletRemoval(prior, published)
                                        undoPosting(prior, published)
                                    }
                            }),
                        receipt = receipt,
                        removedCard = removedCard,
                    )
            }
        }
    }

    fun patch(vararg values: Pair<String, Any?>, message: String = "", back: Boolean = false) {
        change(message, back) { raw.patched(*values) }
    }

    fun setHidden() = patch("maskAmounts" to !book.hidden, message = if (book.hidden) "金额已显示" else "金额已隐藏")

    internal fun save(page: Route, form: EntryForm, swap: () -> Unit) {
        val item = form.prepare(book)
        val ticket = form.suggestion
        if (ticket != null) try {
            ticket.validate(book, item)
        } catch (e: IllegalArgumentException) {
            form.clearSuggestion()
            throw e
        }
        val edit = form.draft.edit
        val proposal = EntryProposal(book, item, edit)
        if (proposal.unchanged) {
            navigation.finishEntry(page, item, edit, false, book)
            return
        }
        confirmFunding(page, proposal, item, swap) { choices ->
            val current = form.prepare(book)
            val repeating = form.repeating
            change(
                when {
                    choices.isNotEmpty() && current.type == "还款" -> "已取回差额并记还款"
                    choices.isNotEmpty() -> "已取回差额并记账"
                    edit -> "修改已保存"
                    else -> "已记一笔"
                },
                undoable = true, receipt = current, pictures = form.pictures.toMap(),
                after = {
                    if (!edit && current.ref.isBlank() && !current.move)
                        appearance.edit { putString("entryUnit:$active", current.currency) }
                    if (!navigation.finishEntry(page, current, edit, repeating, book)) {
                        showSavedDay(current)
                    }
                    if (!edit && foreground) sounds.play(0, book)
                },
            ) {
                ticket?.validate(this, current)
                proposal.post(this, current, choices)
            }
        }
    }

    internal fun showSavedDay(item: Bill) {
        sheets.closeAll()
        navigation.select(RizhangTab.Ledger)
        navigation.current.reset()
        calendar = false
        day = LocalDate.parse(item.day)
        tickets.filter = "全部"
        tickets.dayId = item.id
    }

    fun switchBook(id: String?, name: String? = null) {
        runJob({
            if (name == null) files.switch(requireNotNull(id)) else files.nameBook(id, name)
        }) { acceptBook(it, false) }
    }

    fun confirmDeletion(info: LocalBook) {
        val expected = books
        val selected = active
        if (info !in expected || !isId(info.id) || expected.size < 2) return
        val change = if (info.id == selected) "删除后将切换到其他账本。\n" else ""
        ask("删除账本「${info.name}」？",
            change + "此账本在本机的流水、账户、照片、备份和偏好将永久删除，无法恢复。已导出的文件和云端数据不受影响。",
            "永久删除", true) {
            if (archiving) say("请等待备份完成后再删除")
            else runJob({ files.deleteBook(info.id, expected, selected) }) { acceptBook(it, true) }
        }
    }

    private fun acceptBook(next: Book, deleted: Boolean) {
        val switched = files.active != active
        publish(next)
        if (switched) {
            newCard = ""
            arrival = null
            removal = null
            drop = WalletDrop.Idle
            banner = null
            dueNotice = ""
            pendingRoute = ""
            navigation.reset()
            calendar = false
            day = LocalDate.now()
            tickets = TicketSelection()
            tabSession++
            art.clear()
            sounds.stop()
            tick()
        }
        say(when {
            switched -> (if (deleted) "账本已删除，" else "") + "已切换到「$bookTitle」"
            deleted -> "账本已删除"
            else -> "名称已更新"
        })
    }

    private var dueNotice = ""

    fun checkDue() {
        val token = "$active/${today()}"
        if (
            dueNotice == token ||
                !loaded ||
                !foreground ||
                busy ||
                stack.isNotEmpty() ||
                pendingRoute.isNotBlank()
        )
            return
        val snapshot = book
        scope.launch {
            val due =
                withContext(Dispatchers.Default) { snapshot.dueNow(LocalDate.now()).isNotEmpty() }
            if (
                snapshot !== book ||
                    !foreground ||
                    busy ||
                    stack.isNotEmpty() ||
                    banner != null ||
                    dueNotice == token
            )
                return@launch
            dueNotice = token
            if (due) open("due")
        }
    }

    fun tick() {
        if (!loaded || busy || !foreground) return
        val d = LocalDate.now()
        if (lastDate != d) {
            if (day == lastDate) day = d
            lastDate = d
            TodayWidget.refresh(app, book)
        }
        val expired = book.trash.filter { it.expired() }.map { it.id }.toSet()
        if (expired.isNotEmpty()) {
            change(after = { tick() }) { purge(expired) }
            return
        }
        if (book.plans.any { it.flag("enabled") && it.str("next") <= now() }) {
            change(after = { tick() }) { runDuePlans() ?: raw }
            return
        }
        val days = book.raw.optInt("androidBackupDays")
        if (days in listOf(1, 7) && !archiving && book.rows.isNotEmpty()) {
            val captured = book
            val id = active
            archiving = true
            scope.launch {
                try {
                    withContext(Dispatchers.IO) {
                        val last = files.archives().firstOrNull()?.lastModified() ?: 0L
                        if (System.currentTimeMillis() - last >= days * 86_400_000L)
                            files.archive(captured, id)
                    }
                } catch (_: Exception) {
                    say("自动备份未完成，请检查本机空间")
                } finally {
                    archiving = false
                }
            }
        }
        Reminder.schedule(app, book)
    }

    fun restore(backup: Backup) {
        runJob({ files.restore(backup) }) {
            publish(it)
            closeAll()
            navigation.reset()
            calendar = false
            day = LocalDate.now()
            tickets = TicketSelection()
            tabSession++
            art.clear()
            say("账本已恢复，共 ${it.rows.size} 笔")
        }
    }
}
