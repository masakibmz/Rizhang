package app.shizhang.pocketledger

import androidx.compose.runtime.*

enum class RizhangTab(val id: String, val title: String, val symbol: String) {
    Ledger("records", "账单", "list.bullet.rectangle"),
    Report("report", "统计", "chart.bar"),
    Compose("compose", "记一笔", "plus.circle.fill"),
    Wallet("wallet", "钱包", "wallet.bifold"),
    Settings("settings", "设置", "gearshape");

    val action get() = this == Compose
    val iconSize get() = if (action) 27 else 21
}

// Navigation.h: a push belongs to the visible navigation controller. A presented
// sheet starts a fresh controller, even if its presenter was itself pushed.
class NavigationStack {
    private val stacks = RizhangTab.entries.filterNot { it.action }.associateWith { SheetStack() }
    var tab by mutableStateOf(RizhangTab.Ledger)
        private set
    val current get() = stacks.getValue(tab)
    val sheets = SheetStack()
    val active by derivedStateOf { current.active + sheets.active }
    val layers by derivedStateOf { current.layers.toList() + sheets.layers.toList() }
    val top get() = layers.lastOrNull()
    val transitioning get() = current.inTransition || sheets.inTransition

    fun select(destination: RizhangTab): Boolean {
        if (destination.action) return false
        tab = destination
        return true
    }

    fun open(page: Route) {
        page.pushed = page.name in pushedPages
        if (page.pushed) page.host = sheets.active.lastOrNull { !it.pushed }
        if (page.pushed && page.host == null) current.push(page) else sheets.push(page)
    }

    fun pop() {
        if (sheets.active.isNotEmpty()) sheets.pop() else current.pop()
    }

    fun finish(page: Route) {
        if (page.pushed && page.host == null) current.finish(page) else sheets.finish(page)
    }

    // Pop the editor and any detail overlays belonging to the same list.
    // Its retained query, scroll state and hosting tab stay alive.
    internal fun finishEntry(page: Route, row: Bill, edit: Boolean, repeat: Boolean, book: Book): Boolean {
        if (active.lastOrNull() !== page) return true
        pop()
        val list = active.lastOrNull { it.name != "detail" }
        val spec = list?.item as? ListFilter
        if (list?.name == "list" && spec != null) {
            if (repeat) {
                val query = list.retain("query") { mutableStateOf(spec.query) }.value
                val matches = if (query.trim() == "待报销") book.pending(row)
                    else book.search(listOf(row), query).isNotEmpty()
                if (!spec.contains(row) || !matches) return false
                list.retain("focusID") { mutableStateOf("") }.value = row.id
            }
            while (active.lastOrNull()?.name == "detail") pop()
            return true
        }
        return edit
    }

    fun reset() {
        sheets.reset()
        stacks.values.forEach { it.reset() }
        tab = RizhangTab.Ledger
    }

    private companion object {
        val pushedPages = setOf(
            "appearance", "widgets", "categorySettings", "manageCategories",
            "list", "books", "cardPrefs", "credit", "accountInfo", "accounts",
            "goals", "goal", "trend", "worth", "trash", "removedAccounts", "exchange", "overview",
        )
    }
}
