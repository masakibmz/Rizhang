package app.shizhang.pocketledger

import android.app.Application
import android.content.Context
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.media.AudioAttributes
import android.media.SoundPool
import android.os.Bundle
import android.util.LruCache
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
        state.tick()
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

class Artwork(private val context: Context) {
    private val bitmaps =
        object : LruCache<String, Bitmap>(26 * 1024 * 1024) {
            override fun sizeOf(key: String, value: Bitmap) = value.allocationByteCount
        }

    fun load(name: String): Bitmap? {
        bitmaps.get(name)?.let {
            return it
        }
        if (!name.matches(Regex("""(?:art|ui)/[\w-]+\.(?:png|jpg)"""))) return null
        return runCatching { context.assets.open(name).use { BitmapFactory.decodeStream(it) } }
            .getOrNull()
            ?.also { bitmaps.put(name, it) }
    }

    fun fromFile(file: File): Bitmap? {
        bitmaps.get(file.path)?.let {
            return it
        }
        return BitmapFactory.decodeFile(file.path)?.also { bitmaps.put(file.path, it) }
    }

    fun clear() = bitmaps.evictAll()

    fun cached(key: String) = bitmaps.get(key)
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
    var side by mutableFloatStateOf(0f)
    var tracking by mutableStateOf(false)
    var expanded by mutableStateOf(false)
    var reversible = false
    var panelHeight = 1f
    var releaseSpeed = 0f
    var zoomed = false
    private val values = mutableMapOf<String, Any>()

    @Suppress("UNCHECKED_CAST")
    fun <T : Any> retain(key: String, init: () -> T): T = values.getOrPut(key, init) as T
}

val LocalRoute = staticCompositionLocalOf<Route> { error("Missing editor") }

@Composable
fun <T : Any> rememberPage(key: String, init: () -> T): T = LocalRoute.current.retain(key, init)

data class Draft(val row: Bill = Bill(), val edit: Boolean = false, val source: String = "")

data class Choice(
    val title: String,
    val list: List<String>,
    val selected: String = "",
    val show: (String) -> String = { it },
    val mark: (String) -> String = { "" },
    val amount: (String) -> String = { "" },
    val tiles: Boolean = false,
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
)

data class Banner(
    val text: String, val undo: (() -> Unit)? = null, val id: String = uuid(),
    val receipt: Bill? = null, val removedCard: String? = null,
)

class RzState(val app: Application) {
    val files = BookFiles(File(app.noBackupFilesDir, "Shizhang"))
    val art = Artwork(app)
    val sounds = Effects(app)
    val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
    var library by mutableStateOf(JSONObject())
    var book by mutableStateOf(Book(newBook()))
    var active by mutableStateOf("default")
    var books by mutableStateOf<List<LocalBook>>(emptyList())
    var day by mutableStateOf(LocalDate.now())
    var tab by mutableIntStateOf(0)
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
    val sheets = SheetStack()
    val stack
        get() = sheets.active

    private val appearance = app.getSharedPreferences("appearance", Context.MODE_PRIVATE)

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
                tick()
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
            sheets.push(Route(name, key, item))
        }
    }

    fun pop() {
        if (!busy) sheets.pop()
    }

    fun closeAll() {
        sheets.closeAll()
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
        if (busy) return
        busy = true
        scope.launch {
            try {
                val result = withContext(Dispatchers.IO) { job() }
                busy = false
                done(result)
            } catch (e: Exception) {
                busy = false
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
        after: () -> Unit = {},
        transform: Book.() -> JSONObject,
    ) {
        val prior = book
        val dateBefore = day
        runJob({
            check(files.current === prior) { "账本已变化，请重新操作" }
            files.publish(prior.transform())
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
                                        val clocks =
                                            updatedRows(
                                                    prior.rows.map { it.data },
                                                    prior.trash.map { it.data },
                                                )
                                                .dict("syncVersions")
                                        prior.raw.patched("syncVersions" to clocks)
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

    fun save(item: Bill, edit: Boolean) {
        change(
            if (edit) "修改已保存" else "已记一笔",
            undoable = true,
            receipt = item,
            after = {
                if (!edit && item.ref.isBlank() && !item.move)
                    appearance.edit { putString("entryUnit:$active", item.currency) }
                closeAll()
                tab = 0
                day = LocalDate.parse(item.day)
                tickets.filter = "全部"
                tickets.dayId = item.id
                if (!edit && foreground) sounds.play(0, book)
            },
        ) {
            post(item, edit)
        }
    }

    fun switchBook(id: String?, name: String? = null) {
        runJob({
            if (name == null) files.switch(requireNotNull(id)) else files.nameBook(id, name)
        }) { next ->
            val switched = files.active != active
            publish(next)
            if (switched) {
                newCard = ""
                arrival = null
                removal = null
                drop = WalletDrop.Idle
                closeAll()
                sheets.reset()
                tab = 0
                day = LocalDate.now()
                tickets = TicketSelection()
                tabSession++
                art.clear()
                sounds.stop()
                tick()
            }
            say(if (switched) "已切换到「$bookTitle」" else "名称已更新")
        }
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
            sheets.reset()
            tab = 0
            day = LocalDate.now()
            tickets = TicketSelection()
            tabSession++
            art.clear()
            say("账本已恢复，共 ${it.rows.size} 笔")
        }
    }
}
