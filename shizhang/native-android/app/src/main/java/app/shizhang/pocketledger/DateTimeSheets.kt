package app.shizhang.pocketledger

import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.snapping.rememberSnapFlingBehavior
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import java.time.*
import kotlin.math.abs
import kotlinx.coroutines.launch

data class DatePick(val date: LocalDate, val home: Boolean, val done: (LocalDate) -> Unit)

data class TimePick(val time: LocalTime, val done: (LocalTime) -> Unit)

fun RzState.chooseDay(date: LocalDate, home: Boolean = false, done: (LocalDate) -> Unit) =
    open("date", item = DatePick(date, home, done))

fun RzState.chooseTime(time: LocalTime, done: (LocalTime) -> Unit) =
    open("time", item = TimePick(time, done))

// Reconfirming the same minute must not mark a second-precision import as edited.
internal fun pickedTimestamp(
    original: String,
    date: LocalDate? = null,
    time: LocalTime? = null,
): String {
    val prior = LocalDateTime.parse(original, timestamp)
    val minute = time?.withSecond(0)?.withNano(0)
    val next =
        if (minute == null || minute == prior.toLocalTime().withSecond(0)) prior.toLocalTime()
        else minute
    return LocalDateTime.of(date ?: prior.toLocalDate(), next).format(timestamp)
}

internal fun dateGrid(month: YearMonth): List<LocalDate?> {
    val start = month.atDay(1).dayOfWeek.value - 1
    val weeks = (start + month.lengthOfMonth() + 6) / 7
    return List(weeks * 7) { index ->
        (index - start + 1).takeIf { it in 1..month.lengthOfMonth() }?.let(month::atDay)
    }
}

@Composable
private fun PickerTop(title: String, done: () -> Unit) {
    val s = rz
    Box(Modifier.fillMaxWidth().height(63.dp)) {
        Box(
            Modifier.align(Alignment.TopCenter)
                .padding(top = 7.dp)
                .size(36.dp, 4.dp)
                .background(pal.muted.copy(.25f), CircleShape)
        )
        Row(
            Modifier.fillMaxWidth()
                .align(Alignment.BottomCenter)
                .height(50.dp)
                .padding(horizontal = 6.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            FitLabel(
                "取消",
                16,
                pal.muted,
                Medium,
                Modifier.width(72.dp).clip(round(14)).hit(style = PressStyle.Key) { s.pop() }.padding(vertical = 11.dp),
                TextAlign.Center,
            )
            FitLabel(title, 17, pal.ink, Semi, Modifier.weight(1f), TextAlign.Center)
            FitLabel(
                "完成",
                16,
                pal.tint,
                Semi,
                Modifier.width(72.dp).clip(round(14)).hit(style = PressStyle.Key) { done() }.padding(vertical = 11.dp),
                TextAlign.Center,
            )
        }
    }
}

private fun LazyListState.closest(): Int {
    val info = layoutInfo
    val center = (info.viewportStartOffset + info.viewportEndOffset) / 2
    return info.visibleItemsInfo.minByOrNull { abs(it.offset + it.size / 2 - center) }?.index
        ?: firstVisibleItemIndex
}

@Composable
private fun Wheel(
    state: LazyListState,
    count: Int,
    title: String,
    modifier: Modifier,
    label: (Int) -> String,
) {
    val scope = rememberCoroutineScope()
    val selected by remember(state) { derivedStateOf { state.closest() } }
    LazyColumn(
        modifier =
            modifier.reserveReturn().height(220.dp).semantics {
                contentDescription = title
                stateDescription = label(selected)
                customActions =
                    listOf(-1, 1).map { step ->
                        CustomAccessibilityAction(if (step < 0) "上一项" else "下一项") {
                            val target = selected + step
                            if (target in 0 until count) scope.launch { state.scrollToItem(target) }
                            target in 0 until count
                        }
                    }
            },
        state = state,
        contentPadding = PaddingValues(vertical = 88.dp),
        flingBehavior = rememberSnapFlingBehavior(state),
    ) {
        items(count) { i ->
            Box(
                Modifier.fillMaxWidth()
                    .height(44.dp)
                    .hit { scope.launch { state.animateScrollToItem(i) } }
                    .graphicsLayer {
                        val info = state.layoutInfo
                        val item = info.visibleItemsInfo.firstOrNull { it.index == i }
                        val offset =
                            ((item?.offset ?: 0) + size.height / 2 -
                                (info.viewportStartOffset + info.viewportEndOffset) / 2f) /
                                size.height.coerceAtLeast(1f)
                        val distance = abs(offset).coerceAtMost(2.5f)
                        alpha = 1f - .34f * distance
                        scaleX = 1f - .08f * distance
                        scaleY = scaleX
                        rotationX = -offset * 14
                    },
                contentAlignment = Alignment.Center,
            ) {
                AmountText(
                    label(i),
                    23,
                    if (i == selected) pal.tint else pal.ink,
                    if (i == selected) Semi else Medium,
                )
            }
        }
    }
}

@Composable
private fun DoubleWheel(content: @Composable RowScope.() -> Unit) {
    Box(Modifier.fillMaxWidth().height(220.dp), contentAlignment = Alignment.Center) {
        Box(
            Modifier.fillMaxWidth()
                .padding(horizontal = 10.dp)
                .height(44.dp)
                .background(pal.soft, round(14))
        )
        Row(
            Modifier.fillMaxWidth().padding(horizontal = 12.dp),
            verticalAlignment = Alignment.CenterVertically,
            content = content,
        )
    }
}

@Composable
fun TimeSheet(spec: TimePick) {
    val s = rz
    val page = LocalRoute.current
    val hour = rememberLazyListState(spec.time.hour)
    val minute = rememberLazyListState(spec.time.minute)
    val scope = rememberCoroutineScope()
    Column(Modifier.fillMaxSize()) {
        PickerTop("选择时间") {
            val result = LocalTime.of(hour.closest(), minute.closest())
            s.completeSheet(page) { spec.done(result) }
        }
        Column(
            Modifier.weight(1f).reserveReturn().verticalScroll(rememberScrollState()).padding(horizontal = Design.inset)
        ) {
            CardBox {
                DoubleWheel {
                    Wheel(hour, 24, "小时", Modifier.weight(1f)) { it.toString().padStart(2, '0') }
                    FitLabel(":", 23, pal.ink, Semi)
                    Wheel(minute, 60, "分钟", Modifier.weight(1f)) { it.toString().padStart(2, '0') }
                }
            }
            Gap(8)
            CTA("现在", secondary = true) {
                val now = LocalTime.now()
                scope.launch { hour.scrollToItem(now.hour) }
                scope.launch { minute.scrollToItem(now.minute) }
            }
        }
    }
}

@Composable
fun DateSheet(spec: DatePick) {
    val s = rz
    val page = LocalRoute.current
    var selected by rememberPage("selected") { mutableStateOf(spec.date) }
    var pickingMonth by rememberPage("pickingMonth") { mutableStateOf(false) }
    val month = YearMonth.from(selected)
    val today = LocalDate.now()
    val years = rememberLazyListState((selected.year - 1).coerceIn(0, 9998))
    val months = rememberLazyListState(selected.monthValue - 1)
    val scope = rememberCoroutineScope()
    fun applyMonth() {
        selected =
            YearMonth.of(years.closest() + 1, months.closest() + 1).dayClamped(selected.dayOfMonth)
        pickingMonth = false
    }
    fun accept(date: LocalDate) {
        s.completeSheet(page) { spec.done(date) }
    }
    Column(Modifier.fillMaxSize()) {
        PickerTop("选择日期") {
            if (pickingMonth) applyMonth()
            accept(selected)
        }
        Column(
            Modifier.weight(1f).verticalScroll(rememberScrollState()).padding(horizontal = 16.dp)
        ) {
            CardBox {
                Row(
                    Modifier.fillMaxWidth().padding(horizontal = 6.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    Row(
                        Modifier.weight(1f)
                            .height(52.dp)
                            .clip(round(14))
                            .hit {
                                if (pickingMonth) applyMonth()
                                else {
                                    pickingMonth = true
                                    scope.launch { years.scrollToItem(selected.year - 1) }
                                    scope.launch { months.scrollToItem(selected.monthValue - 1) }
                                }
                            }
                            .padding(horizontal = 12.dp),
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        AmountText(
                            if (pickingMonth) "返回日历"
                            else "${selected.year}年${selected.monthValue}月",
                            18,
                            pal.ink,
                            Bold,
                            Modifier.weight(1f, false),
                        )
                        Space(5)
                        Glyph(if (pickingMonth) "ChevronUp" else "ChevronDown", 16, pal.tint)
                    }
                    if (!pickingMonth) {
                        IconTap("ChevronLeft", "上个月", ink = pal.tint, size = 19) {
                            if (month > YearMonth.of(1, 1)) selected = selected.minusMonths(1)
                        }
                        IconTap("ChevronRight", "下个月", ink = pal.tint, size = 19) {
                            if (month < YearMonth.of(9999, 12)) selected = selected.plusMonths(1)
                        }
                    }
                }
                if (pickingMonth) {
                    DoubleWheel {
                        Wheel(years, 9999, "年份", Modifier.weight(1f)) { "${it + 1}年" }
                        Wheel(months, 12, "月份", Modifier.weight(1f)) { "${it + 1}月" }
                    }
                    Gap(16)
                } else {
                    Row(Modifier.padding(horizontal = 6.dp)) {
                        for (c in "一二三四五六日") AmountText(
                            c.toString(),
                            13,
                            pal.muted,
                            Medium,
                            Modifier.weight(1f).heightIn(max = 22.dp),
                            TextAlign.Center,
                        )
                    }
                    Gap(6)
                    val days = remember(month) { dateGrid(month).chunked(7) }
                    days.forEach { week ->
                        Row(Modifier.fillMaxWidth().padding(horizontal = 6.dp)) {
                            week.forEach { date ->
                                val active = date == selected
                                val cell =
                                    Modifier.weight(1f).height(if (spec.home) 50.dp else 44.dp)
                                if (date == null) Spacer(cell)
                                else
                                    Box(
                                        cell
                                            .clip(CircleShape)
                                            .semantics { this.selected = active }
                                            .hit(date.toString()) { selected = date },
                                        contentAlignment = Alignment.Center,
                                    ) {
                                        Box(
                                            Modifier.size(38.dp)
                                                .background(
                                                    if (active) pal.tint
                                                    else
                                                        androidx.compose.ui.graphics.Color
                                                            .Transparent,
                                                    CircleShape,
                                                ),
                                            contentAlignment = Alignment.Center,
                                        ) {
                                            AmountText(
                                                date.dayOfMonth.toString(),
                                                17,
                                                when {
                                                    active -> pal.onTint
                                                    date == today -> pal.tint
                                                    else -> pal.ink
                                                },
                                                if (active || date == today) Bold else Medium,
                                            )
                                        }
                                    }
                            }
                        }
                    }
                    Gap(12)
                }
            }
            Gap(10)
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                val options = if (spec.home) listOf("回到今天") else listOf("今天", "昨天", "前天")
                options.forEachIndexed { i, label ->
                    CTA(label, Modifier.weight(1f), secondary = true) {
                        if (spec.home) accept(LocalDate.now())
                        else {
                            selected = LocalDate.now().minusDays(i.toLong())
                            pickingMonth = false
                        }
                    }
                }
            }
            Gap(8)
        }
    }
}
