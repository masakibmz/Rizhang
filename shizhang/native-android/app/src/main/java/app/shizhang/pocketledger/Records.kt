package app.shizhang.pocketledger

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.net.Uri
import androidx.compose.animation.*
import androidx.compose.animation.core.*
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.shape.*
import androidx.compose.foundation.text.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.*
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.layout.onSizeChanged
import androidx.compose.ui.platform.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.text.input.*
import androidx.compose.ui.text.style.*
import androidx.compose.ui.unit.*
import java.io.ByteArrayOutputStream
import java.time.*
import java.time.temporal.ChronoUnit
import kotlin.math.*
import kotlinx.coroutines.*

private val noteWhitespace = Regex("[\\s\\p{Z}]+")
internal fun recordNote(value: String) = value.trim().replace(noteWhitespace, " ")

internal fun accountWidth(room: Float, account: Float, note: Float) =
    if (note <= 0) room else min(account, max(room * .47f, room - min(70f, note)))

@Composable
private fun naturalWidth(text: String, size: Int, weight: FontWeight): Float {
    val measure = rememberTextMeasurer()
    val density = LocalDensity.current
    return remember(text, size, weight, measure, density) {
        val style = TextStyle(fontSize = size.sp, fontWeight = weight, fontFeatureSettings = "tnum")
        with(density) { measure.measure(text, style, maxLines = 1).size.width.toDp().value + 1 }
    }
}

@Composable
internal fun AccountAndNote(account: String, memo: String, receipt: Boolean, modifier: Modifier) {
    val size = if (receipt) 14 else 13
    val weight = if (receipt) Medium else FontWeight.Normal
    val c = pal
    BoxWithConstraints(modifier, contentAlignment = Alignment.CenterStart) {
        val note = if (memo.isBlank()) "" else " · $memo"
        val room = maxWidth.value
        val measured = naturalWidth(account, size, weight)
        val accountW = if (note.isEmpty()) room else accountWidth(room, measured, naturalWidth(note, 13, Medium))
        Row(verticalAlignment = Alignment.CenterVertically) {
            if (measured * .78f > accountW)
                T(account, size, c.muted, weight, Modifier.width(accountW.dp))
            else FitLabel(account, size, c.muted, weight, Modifier.width(accountW.dp))
            if (note.isNotEmpty()) T(note, 13, if (receipt) c.ink else c.muted, Medium, Modifier.weight(1f))
        }
    }
}

@Composable
internal fun TimelineRecord(row: Bill, selected: Boolean, anchors: RecordAnchors) {
    val s = rz
    val b = bk
    val c = pal
    val label = b.label(row)
    val memo = recordNote(row.note)
    val price = if (b.hidden) "••••" else
        (if (row.move) "" else if (row.credit) "+" else "−") + decimal(row.amount)
    BoxWithConstraints(Modifier.fillMaxWidth().height(70.dp).hit {
        s.tickets.dayId = row.id
        s.openRecord(row, anchors)
    }) {
        if (selected) {
            Box(Modifier.padding(horizontal = 10.dp, vertical = 4.dp).fillMaxSize().background(c.soft, round(14)))
            Box(Modifier.offset(13.dp, 27.dp).size(3.dp, 16.dp).background(c.tint, CircleShape))
        }
        Box(Modifier.offset(23.dp, 21.dp).size(42.dp, 28.dp), contentAlignment = Alignment.CenterStart) {
            FitLabel(row.time, 13, c.muted)
        }
        Box(Modifier.offset(76.dp, 15.dp)) {
            Tile(row.label, 39, row.category, Modifier.recordPart(anchors, 0, row).flightIcon(row, true))
        }
        val right = maxWidth.value - 23
        val room = (right - 128 - 8).coerceAtLeast(1f)
        val cap = min(120f, room * .60f)
        val priceW = if (memo.isEmpty()) cap else min(cap, naturalWidth(price, 17, Bold))
        val titleW = room - priceW
        val nameW = naturalWidth(label, 16, Semi)
        val spare = titleW - nameW - 8
        val inline = memo.isNotEmpty() && spare >= min(56f, naturalWidth(memo, 13, Medium))
        val below = memo.isNotEmpty() && !inline
        Box(Modifier.offset(128.dp, 10.dp).size(titleW.dp, 26.dp), contentAlignment = Alignment.CenterStart) {
            FitLabel(label, 16, c.ink, Semi, Modifier.recordPart(anchors, 1, row))
        }
        if (inline) Box(Modifier.offset((136 + nameW).dp, 11.dp).size(spare.dp, 24.dp),
            contentAlignment = Alignment.CenterStart) { T(memo, 13, c.muted, Medium) }
        Box(Modifier.offset((right - priceW).dp, if (below) 10.dp else 17.dp)
            .size(priceW.dp, if (below) 26.dp else 36.dp), contentAlignment = Alignment.CenterEnd) {
            AmountText(price, 17, c.bill(row), Bold, Modifier.recordPart(anchors, 2, row, price))
        }
        AccountAndNote(row.accountText(b), if (below) memo else "", false,
            Modifier.offset(128.dp, 36.dp).size((if (below) room + 8 else titleW).dp, 23.dp))
    }
}

fun loadPicture(context: Context, uri: Uri, limit: Int): Bitmap {
    val resolver = context.contentResolver
    val meta = BitmapFactory.Options().apply { inJustDecodeBounds = true }
    resolver.openInputStream(uri)?.use { BitmapFactory.decodeStream(it, null, meta) }
    require(meta.outWidth > 0 && meta.outHeight > 0) { "读取图片失败" }
    var sample = 1
    while (max(meta.outHeight, meta.outWidth) / sample > limit * 1.65f) sample *= 2
    val options = BitmapFactory.Options().apply { inSampleSize = sample }
    val image =
        resolver.openInputStream(uri)?.use { BitmapFactory.decodeStream(it, null, options) }
            ?: error("读取图片失败")
    val scale = limit.toFloat() / max(image.width, image.height)
    if (scale >= 1f) return image
    return Bitmap.createScaledBitmap(
            image,
            (image.width * scale).roundToInt().coerceAtLeast(1),
            (image.height * scale).roundToInt().coerceAtLeast(1),
            true,
        )
        .also { if (it !== image) image.recycle() }
}

fun compressPicture(context: Context, uri: Uri): ByteArray {
    val bmp = loadPicture(context, uri, 1680)
    try {
        for (q in listOf(86, 73, 58, 40)) {
            val bytes = ByteArrayOutputStream()
            if (bmp.compress(Bitmap.CompressFormat.JPEG, q, bytes) && bytes.size() <= 2_000_000)
                return checkedImage(bytes.toByteArray())
        }
        error("图片过大，请更换图片")
    } finally {
        bmp.recycle()
    }
}

@Composable
fun ArtPicture(
    name: String,
    modifier: Modifier = Modifier,
    photo: Boolean = false,
    scale: ContentScale = ContentScale.Crop,
    bytes: ByteArray? = null,
) {
    val s = rz
    val file =
        remember(name, photo, s.active) {
            if (photo && isId(name)) s.files.photo(name, s.active) else null
        }
    val bitmap = artwork(file?.path ?: "art/$name", file = file, bytes = bytes)
    bitmap?.let { Image(it.image, null, it.fade(modifier), contentScale = scale) } ?: Box(modifier)
}

@Composable
fun PhotoScreen(key: String) {
    var zoom by remember { mutableFloatStateOf(1f) }
    val page = LocalRoute.current
    SideEffect { page.zoomed = zoom > 1.001f }
    var shift by remember { mutableStateOf(Offset.Zero) }
    var viewport by remember { mutableStateOf(androidx.compose.ui.unit.IntSize.Zero) }
    val state = rememberTransformableState { scale, pan, _ ->
        zoom = (zoom * scale).coerceIn(1f, 5f)
        val dx = viewport.width * (zoom - 1) * .5f
        val dy = viewport.height * (zoom - 1) * .5f
        shift = Offset((shift.x + pan.x).coerceIn(-dx, dx), (shift.y + pan.y).coerceIn(-dy, dy))
    }
    Column {
        SheetHeader(
            "账单图片",
            "复位",
            {
                zoom = 1f
                shift = Offset.Zero
            },
        )
        Box(
            Modifier.fillMaxSize()
                .onSizeChanged { viewport = it }
                .clipToBounds()
                .transformable(state),
            contentAlignment = Alignment.Center,
        ) {
            ArtPicture(
                key,
                Modifier.fillMaxSize().graphicsLayer {
                    scaleX = zoom
                    scaleY = zoom
                    translationX = shift.x
                    translationY = shift.y
                },
                true,
                ContentScale.Fit,
            bytes = page.item as? ByteArray,
            )
        }
    }
}

@Composable
fun BillList(spec: ListFilter) {
    val b = bk
    val s = rz
    var query by rememberPage("query") { mutableStateOf(spec.query) }
    var searching by remember { mutableStateOf(false) }
    val all = remember(b, spec) { b.rows.filter(spec::contains) }
    val displayed by
        produceState(all, query, all) {
            val q = query
            searching = q.isNotBlank()
            if (q.isEmpty()) value = all
            else {
                delay(110)
                value =
                    withContext(Dispatchers.Default) {
                        if (q.trim() == "待报销") all.filter { b.pending(it) } else b.search(all, q)
                    }
            }
            searching = false
        }
    val listState = rememberPage("billList") { LazyListState() }
    var focusID by rememberPage("focusID") { mutableStateOf("") }
    LaunchedEffect(displayed, focusID) {
        if (focusID.isNotBlank()) {
            val index = displayed.indexOfFirst { it.id == focusID }
            if (index >= 0) {
                listState.scrollToItem(index)
                focusID = ""
            }
        }
    }
    val totals = remember(displayed) { displayed.sumBills() }
    val pending = remember(displayed) { displayed.filter { b.pending(it) }.sumOf { it.amount } }
    Column(Modifier.fillMaxSize()) {
        SheetHeader(
            spec.title,
            if (spec.parent.isNotEmpty()) "趋势" else "",
            if (spec.parent.isNotEmpty()) ({ s.open("trend", item = spec.copy(query = query)) })
            else null,
        )
        Field(
            query,
            "搜索分类、账户、备注或金额",
            Modifier.padding(horizontal = 16.dp),
            autofocus = spec.title == "搜索账单",
            icon = "Search",
        ) {
            query = it
        }
        Row(
            Modifier.fillMaxWidth().padding(horizontal = Design.inset, vertical = 13.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            FitLabel(
                if (searching) "正在搜索…" else "共 ${displayed.size} 笔",
                14,
                pal.muted,
                Medium,
                Modifier.weight(1f),
            )
            val income = totals.expense == 0L && totals.income != 0L
            T(if (income) "总收入" else "总支出", 13, pal.muted)
            Space(6)
            Amount(
                if (income) totals.income else totals.expense,
                17,
                if (income) pal.income else pal.expense,
                Modifier.weight(2f),
                TextAlign.End,
            )
        }
        if (pending > 0)
            AmountText(
                "待报销   " + money(pending, b.hidden),
                14,
                pal.tint,
                Semi,
                Modifier.padding(start = Design.inset, bottom = 12.dp),
            )
        LazyColumn(
            Modifier.weight(1f)
                .padding(horizontal = Design.inset)
                .clip(ContinuousCorner(Design.card.toFloat(), topOnly = true))
                .background(pal.paper),
            state = listState,
        ) {
            if (displayed.isEmpty())
                item {
                    Placeholder(
                        if (query.isEmpty()) "还没有账单" else "没有找到相关记录",
                        icon = if (query.isEmpty()) "ReceiptText" else "Search",
                        action = if (query.isBlank()) "记一笔" else "清除搜索",
                        click = { if (query.isBlank()) s.entry() else query = "" },
                    )
                }
            itemsIndexed(displayed, key = { _, v -> v.id }) { i, r ->
                if (i == 0 || displayed[i - 1].day != r.day) {
                    T(
                        r.day,
                        14,
                        pal.muted,
                        Semi,
                        Modifier.fillMaxWidth().padding(horizontal = Design.inset, vertical = 12.dp),
                    )
                } else Line(67)
                BillRow(r)
            }
        }
    }
}

@Composable
fun BillDetail(id: String) {
    val s = rz
    val b = bk
    val r = b.byId[id] ?: LocalRoute.current.deletedBill
    if (r == null) {
        SheetPage("账单详情") { Placeholder("账单已移除") }
        return
    }
    SheetPage("账单详情", "编辑", { s.entry(Draft(r, true)) }) {
        val page = LocalRoute.current
        Column(
            Modifier.fillMaxWidth().padding(vertical = 12.dp),
            horizontalAlignment = Alignment.CenterHorizontally,
        ) {
            Tile(r.label, 56, r.category, Modifier.recordTarget(page, 0))
            Gap(9)
            T(b.label(r), 18, pal.ink, Bold, Modifier.recordTarget(page, 1))
            Gap(4)
            Amount(r.amount, 36, pal.bill(r), Modifier.recordTarget(page, 2, money(r.amount, b.hidden)), weight = Heavy)
        }
        BillFields(r, Modifier.fillMaxWidth().recordFields(page))
    }
}

@Composable
private fun BillFields(r: Bill, modifier: Modifier) {
    val s = rz
    val b = bk
    val page = LocalRoute.current
    val id = r.id
    Column(modifier) {
        val remaining = if (r.type == "支出") r.amount - b.refunded(id) else 0L
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            CTA("再记一笔", Modifier.weight(1f), secondary = true) { s.entry(b.repeatDraft(r)) }
            if (remaining > 0) {
                CTA("记录退款", Modifier.weight(1f), secondary = true) {
                    var draft =
                        Bill(
                            type = "退款",
                            amount = remaining,
                            category = r.category,
                            sub = r.sub,
                            from = r.from,
                            flag = r.flag,
                            ref = r.id,
                        )
                    if (r.rate != null && remaining == r.amount)
                        draft =
                            draft.copy(original = r.original, rate = r.rate, currency = r.currency)
                    s.entry(Draft(draft))
                }
            }
        }
        Gap()
        if (r.type == "支出") {
            CardBox {
                Toggle("待报销", b.pending(r), "只设置标记，收款后可手动取消") {
                    s.change("标记已更新") { markPending(r) }
                }
            }
            Gap()
        }
        CardBox {
            val fields = buildList {
                add("时间" to r.date)
                add("类型" to r.type)
                if (r.category.isNotEmpty()) add("一级分类" to b.categoryName(r.kind, "", r.category))
                if (r.sub.isNotEmpty()) add("二级分类" to b.categoryName(r.kind, r.category, r.sub))
                if (r.rate != null) {
                    add("原币金额" to ("${r.currency} " + money(r.original, b.hidden, false)))
                    add("锁定汇率" to "1 ${r.currency} = ${r.rate.text()} CNY")
                }
                add((if (r.move) "转出账户" else "账户") to b.accountName(r.from).ifBlank { "未指定账户" })
                if (r.move) add("转入账户" to b.accountName(r.to))
                if (r.coupon != 0L) add("优惠券" to money(r.coupon, b.hidden))
                if (r.fee != 0L) add("手续费" to money(r.fee, b.hidden))
                if (b.refunded(id) > 0L) {
                    add("已退款" to money(b.refunded(id), b.hidden))
                    add("净支出" to money(r.amount - b.refunded(id), b.hidden))
                }
                if (r.note.isNotBlank()) add("备注" to r.note)
                if (r.tags.isNotBlank()) add("标签" to r.tags)
                if (r.flag.isNotBlank()) add("账单标记" to r.flag)
                add("来源" to if (r.data.str("origin") == "qianji") "钱迹导入" else "日账")
            }
            fields.forEachIndexed { i, (key, value) ->
                if (i > 0) Line()
                Row(
                    Modifier.fillMaxWidth()
                        .heightIn(min = 50.dp)
                        .padding(horizontal = 16.dp, vertical = 11.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    T(key, 15, pal.muted, modifier = Modifier.width(84.dp))
                    if (key in listOf("原币金额", "锁定汇率", "优惠券", "手续费", "已退款", "净支出"))
                        AmountText(value, 15, pal.ink, Medium, Modifier.weight(1f), TextAlign.End)
                    else T(value, 15, pal.ink, Medium, Modifier.weight(1f), TextAlign.End, 30)
                }
            }
        }
        if (r.ref in b.byId) {
            Gap()
            CardBox { Option("查看关联原单", icon = "ReceiptText") { s.open("detail", r.ref) } }
        }
        val links = b.rows.filter { it.ref == id }
        if (links.isNotEmpty()) {
            Gap()
            Section("关联记录")
            CardBox { for (link in links) BillRow(link) }
        }
        if (r.photos.isNotEmpty()) {
            Gap()
            Section("账单图片")
            if (!b.hidden)
                Row(
                    Modifier.reserveReturn(edgeAllowed = true).horizontalScroll(rememberScrollState()),
                    horizontalArrangement = Arrangement.spacedBy(9.dp),
                ) {
                    for (photo in r.photos) ArtPicture(
                        photo,
                        Modifier.size(84.dp).clip(round(15)).hit("查看图片") {
                            s.open("picture", photo)
                        },
                        true,
                    )
                }
            else Hint("金额已隐藏，图片暂不展示。")
        }
        Gap(20)
        CTA("移入回收站", danger = true, secondary = true) {
            s.ask("移入回收站？", "该账单退出收支和账户余额，30 天内可以恢复。", "移入", true) {
                s.change("账单已移入回收站", back = true, undoable = true, after = {
                    // Keep the real bill on the closing sheet. Its source row no longer exists.
                    page.deletedBill = r
                    page.reversible = false
                    s.sounds.play(3, s.book)
                }) {
                    moveToTrash(id)
                }
            }
        }
    }
}

@Composable
fun TrashScreen() {
    val s = rz
    val b = bk
    val rows = b.trash
    Column(Modifier.fillMaxSize()) {
        SheetHeader("账单回收站", "清空", if (rows.isEmpty()) null else ({
            s.ask("彻底清空回收站？", "将清除回收站里的 ${rows.size} 笔账单，无法在此恢复。此前保存的备份不受影响。",
                "彻底清空", true) {
                s.change("回收站已清空") {
                    check(trash === rows) { "回收站已变化，请核对当前记录后重新清空" }
                    purge(rows.map { it.id }.toSet())
                }
            }
        }))
        if (rows.isEmpty()) {
            CardBox(Modifier.padding(horizontal = Design.inset, vertical = 24.dp)) {
                Placeholder("回收站为空", "删除的账单会在这里保留 30 天。", "Trash2", "返回设置") { s.pop() }
            }
            return@Column
        }
        T("${rows.size} 笔 · 删除 30 天后自动清除\n恢复后按原日期更新收支和账户余额。", 13, pal.muted,
            modifier = Modifier.padding(horizontal = Design.inset, vertical = 10.dp), lines = 2)
        LazyColumn(Modifier.padding(horizontal = Design.inset).padding(bottom = 16.dp)
            .clip(round(Design.card)).background(pal.paper)) {
            itemsIndexed(rows, key = { _, row -> row.id }) { index, row ->
                val deleted = row.data.str("deletedAt")
                val left = ChronoUnit.DAYS.between(LocalDate.now(), LocalDate.parse(deleted.take(10)).plusDays(30))
                val expiry = if (left <= 0) "今天到期" else "剩余 ${min(30L, left)} 天"
                Box {
                    if (index > 0) Line()
                    Row(Modifier.fillMaxWidth().height(92.dp).padding(end = 12.dp),
                        verticalAlignment = Alignment.CenterVertically) {
                        Column(Modifier.weight(1f).fillMaxHeight().hit("查看已删除记录") {
                            val message = "${row.type} · ${money(row.amount, b.hidden)}\n${row.accountText(b)}" +
                                "\n${row.date}\n删除于 $deleted\n${row.note}" +
                                if (row.photos.isNotEmpty()) "\n账单图片将随记录一并恢复。" else ""
                            s.ask(b.label(row), message, "彻底删除", true) {
                                s.ask("彻底删除？", "该操作无法撤销。", "彻底删除", true) {
                                    s.change("已清除") {
                                        check(trash.any { it === row }) { "回收站已变化" }
                                        purge(setOf(row.id))
                                    }
                                }
                            }
                        }.padding(start = 16.dp, end = 8.dp, top = 10.dp)) {
                            Row(Modifier.height(26.dp), verticalAlignment = Alignment.CenterVertically) {
                                T(b.label(row), 16, pal.ink, Semi, Modifier.weight(.44f))
                                Space(4)
                                Amount(row.amount, 16, pal.bill(row), Modifier.weight(.56f), TextAlign.End)
                            }
                            T("${row.day} · ${row.type} · ${row.accountText(b)}", 13, pal.muted,
                                modifier = Modifier.height(22.dp))
                            FitLabel("${deleted.drop(5).take(11)} 删除 · $expiry", 13, if (left <= 1) pal.tint else pal.muted)
                        }
                        Box(Modifier.size(62.dp, 44.dp).clip(round(14)).background(pal.soft)
                            .hit("恢复${b.label(row)}", style = PressStyle.Key) {
                                s.change("已恢复") {
                                    check(trash.any { it === row }) { "回收站已变化" }
                                    recover(row.id)
                                }
                            }, contentAlignment = Alignment.Center) { T("恢复", 15, pal.tint, Semi) }
                    }
                }
            }
        }
    }
}
