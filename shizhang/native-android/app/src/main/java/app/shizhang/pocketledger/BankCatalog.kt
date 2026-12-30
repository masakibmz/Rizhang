package app.shizhang.pocketledger

import org.json.JSONObject

internal fun bankKind(kind: Int) = kind == 1 || kind == 2 || kind == 5

// The public library is built from native-ios/bank-art.mjs. Keep its order
// and keep search-only romanizations out of speech and receipt parsing.
internal class BankCatalog(library: JSONObject) {
    val names = library.strings("bankNames")
    val aliases = names.associateWith { library.dict("bankAliases").strings(it) }
    private val terms =
        names.associateWith { name ->
            val search = library.dict("bankSearch").str(name)
            val extra =
                when (name) {
                    "邮储银行" -> "youzhengchuxuyinhang zhongguoyouzhengchuxuyinhang yzcxyh zgyzcxyh"
                    "浦发银行" -> "shanghaipudongfazhanyinhang shpdfzyh"
                    "绵阳市商业银行" -> "mianyangshishangyeyinhang myssyyh"
                    "乐山市商业银行" -> "leshanshishangyeyinhang lsssyyh"
                    "宜宾市商业银行" -> "yibinshishangyeyinhang ybssyyh"
                    "工商银行" -> "zhongguogongshangyinhang zggsyh"
                    "建设银行" -> "zhongguojiansheyinhang zgjsyh"
                    "农业银行" -> "zhongguonongyeyinhang zgnyyh"
                    "光大银行" -> "zhongguoguangdayinhang zggdyh"
                    "民生银行" -> "zhongguominshengyinhang zgmsyh"
                    else -> ""
                }
            "$name $search $extra " + aliases.getValue(name).joinToString(" ")
        }
    private val prefixes =
        aliases
            .flatMap { (bank, values) -> values.filter(String::isNotEmpty).map { it to bank } }
            .sortedByDescending { it.first.length }

    fun match(issuer: String): String? {
        if (issuer.isBlank()) return null
        if (issuer in names) return issuer
        names
            .firstOrNull { it in issuer }
            ?.let {
                return it
            }
        return prefixes.firstOrNull { issuer.startsWith(it.first) }?.second
    }

    fun quick(current: String): List<String> {
        val first = names.take(16)
        return if (current.isBlank() || current in first) first else first.take(15) + current
    }

    fun options(book: Book, current: String): List<String> = buildList {
        if (current.isNotBlank() && current !in names) add(current)
        addAll(names)
        for (key in book.accounts) {
            val issuer = book.wallet.dict(key).str("issuer")
            if (
                bankKind(book.accountType(key)) &&
                    issuer.isNotBlank() &&
                    match(issuer) == null &&
                    issuer !in this
            )
                add(issuer)
        }
    }

    fun matches(name: String, query: String): Boolean {
        val q = query.trim().lowercase()
        val keywords = terms[name] ?: name
        return keywords.contains(q, true)
    }

    fun custom(raw: String): String? {
        val name = raw.trim()
        if (name.length !in 1..32 || name.any { it.isISOControl() }) return null
        return match(name) ?: name
    }
}

internal data class BankPick(val selected: String, val apply: (String) -> Unit)
