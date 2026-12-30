package app.shizhang.pocketledger

import java.io.File
import java.io.IOException
import java.nio.file.Files
import org.junit.Assert.*
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder

class BookRemovalTest {
    @get:Rule val temp = TemporaryFolder()

    private fun BookFiles.remove(id: String) = deleteBook(id, books, active)

    @Test fun protectDefaultLastAndStaleConfirmation() {
        val root = temp.newFolder()
        val files = BookFiles(root)
        files.open()
        assertThrows(IllegalArgumentException::class.java) { files.remove("default") }
        files.nameBook(null, "测试甲")
        val id = files.active
        val expected = files.books
        for (key in listOf("default", "../default", uuid()))
            assertThrows(IllegalArgumentException::class.java) { files.remove(key) }
        files.nameBook(id, "测试乙")
        assertThrows(IllegalStateException::class.java) { files.deleteBook(id, expected, id) }
        BookFiles(root).apply { open(); nameBook(id, "外部更名") }
        assertThrows(IllegalStateException::class.java) { files.remove(id) }
        assertTrue(File(root, id).isDirectory)
    }

    @Test fun deleteActiveSkipsUnreadableSiblingAndCleansOnlyItsOwnFiles() {
        val root = temp.newFolder()
        val cleared = mutableListOf<String>()
        val files = BookFiles(root, clearPreferences = { cleared.add(it) })
        files.open()
        files.nameBook(null, "保留")
        val sibling = files.active
        files.publish(files.current.raw.patched("budget" to 1234))
        files.nameBook(null, "移除")
        val id = files.active
        val body = File(root, id)
        File(body, "fixture").writeText("synthetic")
        File(root, "default/slot0.json").writeText("invalid")
        val next = files.remove(id)
        assertEquals(1234L, next.budget)
        assertSame(next, files.current)
        assertEquals(sibling, files.active)
        assertEquals(listOf(id), cleared)
        assertFalse(body.exists())
        assertFalse(File(root, ".removing-$id").exists())
        assertArrayEquals(File(root, "books.json").readBytes(), File(root, "books.recovery.json").readBytes())
        assertEquals(1234L, BookFiles(root).open().budget)
    }

    @Test fun noReadableAlternativeKeepsCurrentBook() {
        val root = temp.newFolder()
        val files = BookFiles(root)
        files.open()
        files.nameBook(null, "唯一可用")
        val active = files.active
        File(root, "default/slot0.json").writeText("invalid")
        assertThrows(IllegalStateException::class.java) { files.remove(active) }
        assertTrue(File(root, active).isDirectory)
        assertEquals(active, files.active)
        assertEquals(2, files.books.size)
    }

    @Test fun eitherIndexWriteFailureRollsBackDirectoryAndState() {
        for (failedName in listOf("books.recovery.json", "books.json")) {
            val root = temp.newFolder()
            val files = BookFiles(root, clearPreferences = { fail("preferences changed") },
                writeIndex = { file, bytes ->
                    if (file.name == failedName) throw IOException("injected")
                    writeAtomically(file, bytes)
                })
            files.open()
            val before = files.nameBook(null, "故障测试")
            val id = files.active
            val bytes = File(root, "books.json").readBytes()
            assertThrows(IllegalStateException::class.java) { files.remove(id) }
            assertSame(before, files.current)
            assertEquals(id, files.active)
            assertFalse(files.recoveryRequired)
            assertTrue(File(root, id).isDirectory)
            assertArrayEquals(bytes, File(root, "books.json").readBytes())
            assertArrayEquals(bytes, File(root, "books.recovery.json").readBytes())
            assertEquals(id, BookFiles(root).apply { open() }.active)
        }
    }

    @Test fun restartRestoresUncommittedStageAndRetriesCommittedCleanup() {
        val root = temp.newFolder()
        val files = BookFiles(root)
        files.open()
        files.nameBook(null, "测试")
        val id = files.active
        val stage = File(root, ".removing-$id")
        Files.move(File(root, id).toPath(), stage.toPath())
        val recovered = BookFiles(root, clearPreferences = { throw IOException("injected") })
        recovered.open()
        assertTrue(File(root, id).isDirectory)
        val current = recovered.switch("default")
        assertThrows(IllegalStateException::class.java) { recovered.remove(id) }
        assertSame(current, recovered.current)
        assertTrue(File(root, id).isDirectory)
        val intact = BookFiles(root)
        intact.open()
        assertEquals(2, intact.books.size)
        assertSame(intact.current, intact.remove(id))
        // Model a process exit between index commit and directory unlink.
        assertTrue(stage.mkdir())
        File(stage, "fixture").writeText("synthetic")
        val reopened = BookFiles(root)
        reopened.open()
        assertEquals("default", reopened.books.single().id)
        assertFalse(stage.exists())
    }
}
