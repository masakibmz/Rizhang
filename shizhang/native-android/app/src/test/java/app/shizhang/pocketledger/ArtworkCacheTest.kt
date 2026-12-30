package app.shizhang.pocketledger

import kotlinx.coroutines.*
import org.junit.Assert.*
import org.junit.Test
import java.util.concurrent.atomic.AtomicInteger

class ArtworkCacheTest {
    @Test fun byteLimitEvictsLeastRecentlyUsed() = runBlocking {
        val cache = ArtworkCache<String>(5) { it.length }
        cache.get("a") { "aa" }
        cache.get("b") { "bbb" }
        assertEquals("aa", cache.cached("a"))
        cache.get("c") { "ccc" }
        assertNull(cache.cached("b"))
        assertEquals("aa", cache.cached("a"))
        assertEquals("xxxxxx", cache.get("large") { "xxxxxx" })
        assertNull(cache.cached("large"))
        assertNull(cache.get("missing") { null })
        cache.clear()
        assertNull(cache.cached("a"))
    }

    @Test fun invalidationWhileDecodingCannotRepopulateTheCache() = runBlocking {
        val cache = ArtworkCache<String>(8) { it.length }
        cache.get("art") {
            cache.clear()
            "old"
        }
        assertNull(cache.cached("art"))
        assertEquals("new", cache.get("art") { "new" })
    }

    @Test fun parallelRequestsShareOneDecodeAndUseSizeBuckets() = runBlocking {
        val count = AtomicInteger()
        val cache = ArtworkCache<String>(64) { it.length }
        val same = artKey("art/a.png", 65)
        assertEquals(same, artKey("art/a.png", 96))
        assertNotEquals(same, artKey("art/a.png", 64))
        assertNotEquals(same, artKey("ui/a.png", 65))
        val results = List(16) {
            async(Dispatchers.Default) { cache.get(same) { count.incrementAndGet().toString() } }
        }.awaitAll()
        assertEquals(setOf("1"), results.toSet())
        assertEquals(1, count.get())
    }
}
