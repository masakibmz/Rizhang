package app.shizhang.pocketledger

import java.io.File
import org.json.JSONObject
import org.junit.Assert.*
import org.junit.Test

class BankCatalogTest {
    private val library =
        JSONObject(File(System.getProperty("rz.artwork"), "RZLibrary.json").readText())
    private val catalog = BankCatalog(library)

    @Test
    fun shortcutsAndSearch() {
        assertEquals(52, catalog.names.size)
        assertEquals(52, catalog.names.distinct().size)
        assertEquals(catalog.names.take(16), catalog.quick(""))
        assertEquals(catalog.names.take(15) + "达州农商银行", catalog.quick("达州农商银行"))
        assertEquals(16, catalog.quick("自选银行").size)
        assertEquals("达州银行", catalog.match("达州商行借记卡"))
        assertEquals("达州农商银行", catalog.match("达州农村商业银行"))
        assertNull(catalog.match("达州"))
        for (q in listOf("达州农商银行", "达州农信", "DZNSYH", " dazhounongshangyinhang ")) assertTrue(
            q,
            catalog.matches("达州农商银行", q),
        )
        assertEquals(listOf("中国银行"), catalog.names.filter { catalog.matches(it, "中国银行") })
        assertTrue(catalog.matches("工商银行", "中国工商银行"))
        assertTrue(catalog.matches("工商银行", "ZGGsyh"))
        assertTrue(catalog.matches("乐山市商业银行", "leshanshishangyeyinhang"))
        assertTrue(catalog.matches("招商银行", "zhaoshangyinhang"))
        assertTrue(catalog.matches("建设银行", "建行"))
        for (name in catalog.names) {
            assertEquals(name, catalog.match(name))
            assertEquals(2, library.dict("bankCards").objects(name).size)
        }
    }

    @Test
    fun customNames() {
        assertNull(catalog.custom("  "))
        assertNull(catalog.custom("长".repeat(33)))
        assertEquals("甲", catalog.custom(" 甲 "))
        assertEquals("乙".repeat(32), catalog.custom("乙".repeat(32)))
        assertEquals("建设银行", catalog.custom(" 建行 "))
        val book = Book(newBook().put("wallet", json("卡" to json("issuer" to "小河银行", "type" to 1))))
        assertEquals(53, catalog.options(book, "小河银行").size)
        assertEquals("小河银行", catalog.options(book, "小河银行").first())
        assertNull(catalog.match("小河银行"))
    }

    @Test
    fun fullDirectoryResolvesToExistingAccounts() {
        val wallet = JSONObject()
        catalog.names.forEachIndexed { index, name ->
            wallet.put("账户$index", json("issuer" to name, "type" to 1))
        }
        val book = Book(newBook().put("wallet", wallet))
        catalog.names.forEachIndexed { index, name ->
            val key = "账户$index"
            val alias = catalog.aliases.getValue(name).firstOrNull() ?: name
            assertEquals(name, key, voiceDraft("用${alias}储蓄卡买咖啡花了13元", book, library)?.from)
            assertEquals(name, key, ocrDraft("实付金额：13.00\n支付方式：$alias", book, library)?.from)
        }
    }

    @Test
    fun bothParsersUseIssuerAndType() {
        val b =
            Book(
                newBook()
                    .put(
                        "wallet",
                        json(
                            "城市卡" to json("issuer" to "达州银行", "type" to 1),
                            "农商借记" to json("issuer" to "达州农商银行", "type" to 1),
                            "农商贷记" to json("issuer" to "达州农商行", "type" to 2),
                        ),
                    )
            )
        for ((name, key) in mapOf("达州商行" to "城市卡", "达州农信储蓄卡" to "农商借记", "达州农村商业银行信用卡" to "农商贷记")) {
            assertEquals(name, key, voiceDraft("用${name}花了13买咖啡", b, library)?.from)
            assertEquals(name, key, ocrDraft("支付成功\n实付金额：13.00\n支付方式：$name", b, library)?.from)
        }
    }
}
