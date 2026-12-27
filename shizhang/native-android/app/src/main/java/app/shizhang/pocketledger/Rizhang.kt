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
        if (savedInstanceState == null) state.receive(intent)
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
}

class Effects(private val context: Context) {
    private var pool: SoundPool? = null
    private var ids = IntArray(4)
    private var channel = 0
    private val ready = mutableSetOf<Int>()
    private var waiting: Pair<Int, Float>? = null

    fun play(index: Int, book: Book, preview: Boolean = false) {
        if (!preview && book.muted) return
        val level = book.raw.optInt("effectVolume", 85).coerceIn(0, 100) / 100f
        if (level == 0f) return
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

data class Banner(val text: String, val undo: (() -> Unit)? = null, val id: String = uuid())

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
    var question by mutableStateOf<Question?>(null)
    var input by mutableStateOf<Input?>(null)
    var chosenId by mutableStateOf("")
    var pendingRoute by mutableStateOf("")
    val stack = mutableStateListOf<Route>()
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

    fun receive(intent: Intent?) {
        val link = intent?.dataString?.trimEnd('/')?.lowercase() ?: return
        if (link in listOf("shizhang://entry", "shizhang://voice", "shizhang://ocr"))
            pendingRoute = link.substringAfter("://")
    }

    fun open(name: String, key: String = "", item: Any? = null) {
        if (!busy) {
            banner = null
            stack.add(Route(name, key, item))
        }
    }

    fun pop() {
        if (!busy && stack.isNotEmpty()) stack.removeAt(stack.lastIndex)
    }

    fun closeAll() {
        stack.clear()
        input = null
        question = null
    }

    fun choose(choice: Choice) = open("choice", item = choice)

    fun entry(draft: Draft? = null) {
        val r = draft ?: Draft(Bill(from = book.suggested("支出", "餐饮", "")))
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

    private fun publish(next: Book) {
        book = next
        books = files.books
        active = files.active
        if (next.muted) sounds.stop()
        runCatching { TodayWidget.refresh(app, next) }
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
                                        "已撤销",
                                        after = {
                                            day = dateBefore
                                            chosenId = ""
                                        },
                                    ) {
                                        val clocks =
                                            updatedRows(
                                                    prior.rows.map { it.data },
                                                    prior.trash.map { it.data },
                                                )
                                                .dict("syncVersions")
                                        prior.raw.patched("syncVersions" to clocks)
                                    }
                            }),
                    )
            }
        }
    }

    fun patch(vararg values: Pair<String, Any?>, message: String = "", back: Boolean = false) {
        change(message, back) { raw.patched(*values) }
    }

    fun setHidden() = patch("maskAmounts" to !book.hidden)

    fun save(item: Bill, edit: Boolean) {
        change(
            if (edit) "修改已保存" else "已记一笔",
            undoable = true,
            after = {
                closeAll()
                tab = 0
                day = LocalDate.parse(item.day)
                chosenId = item.id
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
                closeAll()
                tab = 0
                day = LocalDate.now()
                chosenId = ""
                art.clear()
                sounds.stop()
                tick()
            }
            say(if (switched) "已切换到「$bookTitle」" else "名称已更新")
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
            tab = 0
            day = LocalDate.now()
            say("账本已恢复，共 ${it.rows.size} 笔")
        }
    }
}
