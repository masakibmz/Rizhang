package app.shizhang.pocketledger

import org.junit.Assert.*
import org.junit.Test

class ReviewTest {
    @Test
    fun linkingIsExplicitUniqueAndIdempotent() {
        val r = Bill(amount = 15800, date = "2024-02-29 11:45:27", data = json("sent" to now()))
        val book = checkedBook(newBook().put("rows", listOf(r.toJson()).array()))
        val header = listOf("ID", "时间", "类型", "分类", "金额")
        val a = listOf("external-id", "2024-02-29 11:45:00", "支出", "餐饮", "158")
        val table = listOf(header, a)
        val review = parseTable(table, book, "synthetic.csv")
        assertEquals(1, review.matchedReturns.size)
        assertEquals(2, checkedBook(review.applyTable(false)).rows.size)
        val linked = checkedBook(review.applyTable(false, false, true))
        assertEquals(r.id, linked.rows.single().data.str("localID"))
        assertEquals(0, parseTable(table, linked, "again.csv").rows.size)
        val duplicate = parseTable(table + listOf(listOf("extra") + a.drop(1)), book, "two.csv")
        assertTrue(duplicate.matchedReturns.isEmpty())
    }

    @Test
    fun splitSourceUpdatesFromLocalEdits() {
        val rows =
            listOf(
                Bill(id = "old", amount = 100, data = json("origin" to "qianji")),
                Bill(id = "mine", amount = 100, data = json("origin" to "qianji", "edited" to true)),
            )
        val b = checkedBook(newBook().put("rows", rows.map { it.toJson() }.array()))
        val review = ImportReview(b, "核对", "", conflicts = rows.map { it.copy(amount = 200) })
        val next = checkedBook(review.applyTable(false, true))
        assertEquals(200L, next.byId.getValue("old").amount)
        assertEquals(100L, next.byId.getValue("mine").amount)
    }
}
