package app.shizhang.pocketledger

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.tween
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.unit.dp
import java.io.File
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext

// Bounded locks coalesce simultaneous misses without retaining paths after eviction.
internal class ArtworkCache<T : Any>(private val capacity: Int, private val bytes: (T) -> Int) {
    private val entries = LinkedHashMap<String, T>(64, .75f, true)
    private val locks = Array(32) { Mutex() }
    private var used = 0
    @Volatile private var generation = 0L

    @Synchronized fun cached(key: String) = entries[key]

    @Synchronized fun clear() {
        generation++
        entries.clear()
        used = 0
    }

    suspend fun get(key: String, decode: () -> T?): T? {
        val epoch = generation
        return locks[key.hashCode() and 31].withLock {
            cached(key)?.let { return@withLock it }
            val image = decode() ?: return@withLock null
            val size = bytes(image)
            synchronized(this) {
                if (epoch == generation && size <= capacity) {
                    while (used > capacity - size) {
                        val oldest = entries.entries.iterator()
                        used -= bytes(oldest.next().value)
                        oldest.remove()
                    }
                    entries[key] = image
                    used += size
                }
            }
            image
        }
    }
}

internal fun artKey(path: String, pixels: Int) = if (pixels <= 0) path else "$path#" + (pixels + 31) / 32 * 32

class Artwork(private val context: Context) {
    private val cache = ArtworkCache<Bitmap>(26 * 1024 * 1024) { it.allocationByteCount }
    @OptIn(kotlinx.coroutines.ExperimentalCoroutinesApi::class)
    private val queue = Dispatchers.IO.limitedParallelism(2)
    private val asset = Regex("""(?:art|ui)/[\w-]+\.(?:png|jpg)""")

    fun clear() = cache.clear()
    fun cached(key: String) = cache.cached(key)

    suspend fun load(path: String, pixels: Int = 0, file: File? = null, bytes: ByteArray? = null): Bitmap? {
        val key = artKey(path, pixels)
        if (bytes == null) cached(key)?.let { return it }
        return withContext(queue) {
            try {
                if (bytes != null) BitmapFactory.decodeByteArray(bytes, 0, bytes.size)
                else cache.get(key) {
                    when {
                        file != null -> BitmapFactory.decodeFile(file.path)
                        !asset.matches(path) -> null
                        else -> context.assets.open(path).use { stream ->
                            val raw = BitmapFactory.decodeStream(stream) ?: return@use null
                            val side = (pixels + 31) / 32 * 32
                            if (side > 0 && raw.width > side)
                                Bitmap.createScaledBitmap(raw, side, maxOf(1, raw.height * side / raw.width), true)
                            else raw
                        }
                    }?.also { it.prepareToDraw() }
                }
            } catch (_: java.io.IOException) { null }
        }
    }
}

internal class LoadedArt(val image: ImageBitmap, private val opacity: Animatable<Float, *>? = null) {
    fun fade(modifier: Modifier) = if (opacity == null) modifier else modifier.graphicsLayer { alpha = opacity.value }
}

@Composable
internal fun artwork(path: String?, side: Int = 0, file: File? = null, bytes: ByteArray? = null): LoadedArt? {
    if (path == null) return null
    val loader = rz.art
    val pixels = with(LocalDensity.current) { side.dp.roundToPx() }
    val id = artKey(path, pixels)
    // Never let a recycled row display its previous subject, even for one frame.
    return key(loader, id, bytes) {
        val cached = remember { if (bytes == null) loader.cached(id)?.let { LoadedArt(it.asImageBitmap()) } else null }
        val animate = motion.full
        cached ?: produceState<LoadedArt?>(null, id, bytes) {
            val image = loader.load(path, pixels, file, bytes)?.asImageBitmap() ?: return@produceState
            val alpha = if (animate) Animatable(0f) else null
            value = LoadedArt(image, alpha)
            alpha?.animateTo(1f, tween(100))
        }.value
    }
}
