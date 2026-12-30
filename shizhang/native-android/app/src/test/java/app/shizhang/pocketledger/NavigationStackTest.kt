package app.shizhang.pocketledger

import org.junit.Assert.*
import org.junit.Test

class NavigationStackTest {
    @Test
    fun orderAndActionNeverReplaceTheActiveStack() {
        val nav = NavigationStack()
        assertEquals(listOf("账单", "统计", "记一笔", "钱包", "设置"), RizhangTab.entries.map { it.title })
        assertEquals(listOf("records", "report", "compose", "wallet", "settings"), RizhangTab.entries.map { it.id })
        assertEquals(listOf("list.bullet.rectangle", "chart.bar", "plus.circle.fill", "wallet.bifold", "gearshape"),
            RizhangTab.entries.map { it.symbol })
        assertEquals(listOf(21, 21, 27, 21, 21), RizhangTab.entries.map { it.iconSize })
        val roots = mapOf(RizhangTab.Ledger to "list", RizhangTab.Report to "trend",
            RizhangTab.Wallet to "accountInfo", RizhangTab.Settings to "trash")
        val pages = roots.mapValues { Route(it.value) }
        for ((tab, page) in pages) {
            assertTrue(nav.select(tab))
            assertTrue(nav.active.isEmpty())
            nav.open(page)
            assertFalse(nav.select(RizhangTab.Compose))
            assertEquals(tab, nav.tab)
            assertSame(page, nav.current.active.single())
            assertTrue(nav.sheets.layers.isEmpty())
        }
        for ((tab, page) in pages) {
            nav.select(tab)
            assertSame(page, nav.top)
            nav.pop()
            assertTrue(nav.active.isEmpty())
            assertSame(page, nav.top)
            nav.finish(page)
            assertNull(nav.top)
        }
    }

    @Test
    fun drillDownRespectsPresentedHostAndResetReleasesEveryBookRoute() {
        val nav = NavigationStack()
        val list = Route("list")
        val trend = Route("trend")
        val detail = Route("detail")
        val child = Route("list")
        listOf(list, trend, detail, child).forEach(nav::open)
        assertEquals(listOf(list, trend), nav.current.active)
        assertSame(detail, child.host)
        assertSame(child, nav.top)
        for (name in listOf("entry", "voice", "ocr", "choice", "input", "date", "account")) {
            val modal = Route(name)
            nav.open(modal)
            assertFalse(modal.pushed)
            nav.pop()
            nav.finish(modal)
            assertSame(child, nav.top)
        }
        nav.pop()
        nav.finish(child)
        assertSame(detail, nav.top)
        nav.reset()
        for (tab in RizhangTab.entries) {
            nav.select(tab)
            assertTrue(nav.layers.isEmpty())
        }
    }
}
