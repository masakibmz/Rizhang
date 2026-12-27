package app.shizhang.pocketledger

import androidx.compose.animation.*
import androidx.compose.animation.core.*
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.shape.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.*
import androidx.compose.ui.input.pointer.*
import androidx.compose.ui.layout.*
import androidx.compose.ui.platform.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.*
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*

internal fun calendarNumber(n: Long, income: Boolean, hidden: Boolean): String {
    if (hidden) return "•••"
    val value = if (abs(n) >= 1_000_000L || n % 100 == 0L) compact(abs(n)) else decimal(abs(n))
    return (if (income) "+" else if (n < 0) "退" else "−") + value
}

@Composable
internal fun CalendarPanel(ym: YearMonth, rows: List<Bill>, date: LocalDate) {
    val s = rz
    val b = bk
    val flight = LocalFlight.current
    val mode = b.raw.optInt("androidCalendarMode").coerceIn(0, 2)
    val icons = b.raw.flag("androidCalendarIcons")
    val days = remember(ym) { dateGrid(ym).chunked(7) }
    val modes = listOf("收支", "支出", "收入")
    Row(
        Modifier.fillMaxWidth().padding(horizontal = 8.dp).height(52.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        FitLabel(
            "明细  ${rows.size} 笔",
            15,
            pal.ink,
            Semi,
            Modifier.weight(1f)
                .hit("本月明细") {
                    s.open("list", item = ListFilter("本月明细", rows.map { it.id }.toSet()))
                }
                .padding(horizontal = 4.dp, vertical = 9.dp),
        )
        Row(
            Modifier.height(44.dp).hit("月历金额") {
                s.choose(
                    Choice("月历金额", modes, modes[mode]) {
                        s.patch("androidCalendarMode" to modes.indexOf(it))
                    }
                )
            },
            verticalAlignment = Alignment.CenterVertically,
        ) {
            FitLabel(modes[mode], 14, pal.tint, Semi, Modifier.widthIn(max = 32.dp))
            Glyph("ChevronDown", 13, pal.tint)
        }
        Box(Modifier.scale(.84f).hit("切换分类图标") { s.patch("androidCalendarIcons" to !icons) }) {
            SwitchTrack(icons) { s.patch("androidCalendarIcons" to it) }
        }
        IconTap("ChevronLeft", "上个月", size = 17) { s.day = date.minusMonths(1) }
        FitLabel(
            "今天",
            14,
            pal.tint,
            Semi,
            Modifier.width(39.dp).hit("今天") { s.day = LocalDate.now() }.padding(vertical = 10.dp),
            TextAlign.Center,
        )
        IconTap("ChevronRight", "下个月", size = 17) { s.day = date.plusMonths(1) }
    }
    Row(Modifier.fillMaxWidth().padding(horizontal = 19.dp).height(24.dp)) {
        for (d in "一二三四五六日") FitLabel(
            d.toString(),
            13,
            pal.muted,
            Medium,
            Modifier.weight(1f),
            TextAlign.Center,
        )
    }
    BoxWithConstraints(Modifier.fillMaxSize().padding(horizontal = 19.dp)) {
        val both = mode == 0
        val minH = if (icons) (if (both) 58 else 52) else if (both) 50 else 46
        val fit = (maxHeight.value - 4) / days.size
        val visibleWeeks = floor(maxHeight.value / minH).toInt().coerceIn(1, days.size)
        val rowH =
            if (fit < minH) (maxHeight.value / visibleWeeks).coerceIn(minH.toFloat(), 96f)
            else min(96f, fit)
        val side =
            min(23f, min((maxWidth.value / 7 - 7) / 2, rowH - 20 - if (both) 26 else 16))
                .toInt()
                .coerceAtLeast(8)
        val scroll = rememberScrollState()
        val d = LocalDensity.current
        val viewport = maxHeight
        LaunchedEffect(date, rowH, viewport, flight?.active) {
            if (flight?.active == true || date == s.day) {
                val index = days.indexOfFirst { date in it }
                if (index >= 0) {
                    val y = with(d) { (rowH * index).dp.roundToPx() }
                    val bottom =
                        with(d) { (rowH * (index + 1)).dp.roundToPx() - viewport.roundToPx() }
                    if (bottom > scroll.value) scroll.scrollTo(bottom)
                    else if (y < scroll.value) scroll.scrollTo(y)
                }
            }
        }
        Column(Modifier.verticalScroll(scroll)) {
            for (week in days) Row(Modifier.fillMaxWidth().height(rowH.dp)) {
                for (day in week) {
                    if (day == null) {
                        Spacer(Modifier.weight(1f))
                        continue
                    }
                    val bills = b.days[day.toString()].orEmpty()
                    val sums = remember(bills) { bills.sumBills() }
                    val selected = day == date
                    val today = day == LocalDate.now()
                    DisposableEffect(day) { onDispose { flight?.cells?.remove(day) } }
                    Column(
                        Modifier.weight(1f)
                            .fillMaxHeight()
                            .padding(horizontal = 1.dp, vertical = 1.dp)
                            .onGloballyPositioned { if (flight != null) flight.cells[day] = it }
                            .clip(round(12))
                            .then(
                                if (selected)
                                    Modifier.background(pal.soft)
                                        .border(1.dp, pal.tint.copy(.48f), round(12))
                                else Modifier
                            )
                            .hit(day.toString()) {
                                s.day = day
                                s.tickets.filter = "全部"
                                s.tab = 0
                            },
                        horizontalAlignment = Alignment.CenterHorizontally,
                        verticalArrangement = Arrangement.Center,
                    ) {
                        Box(contentAlignment = Alignment.Center) {
                            FitLabel(
                                day.dayOfMonth.toString(),
                                if (icons) 14 else 15,
                                if (selected || today) pal.tint else pal.ink,
                                Semi,
                                Modifier.heightIn(max = 18.dp),
                            )
                            if (today)
                                Box(
                                    Modifier.align(Alignment.TopEnd)
                                        .offset(x = 4.dp)
                                        .size(4.dp)
                                        .background(pal.tint, CircleShape)
                                )
                        }
                        if (icons)
                            Row(
                                Modifier.height(side.dp),
                                horizontalArrangement = Arrangement.spacedBy(2.dp),
                            ) {
                                bills.firstOrNull()?.let { Tile(it.label, side, it.category) }
                                if (bills.size == 2) Tile(bills[1].label, side, bills[1].category)
                                if (bills.size > 2)
                                    FitLabel(
                                        "+${bills.size-1}",
                                        11,
                                        pal.tint,
                                        Semi,
                                        Modifier.size(side.dp).background(pal.soft, round(5)),
                                        TextAlign.Center,
                                    )
                            }
                        for (income in listOf(false, true)) {
                            if (!both && (income != (mode == 2))) continue
                            val n = if (income) sums.income else sums.expense
                            Box(Modifier.height(if (both) 12.dp else 16.dp)) {
                                if (n != 0L)
                                    AmountText(
                                        calendarNumber(n, income, b.hidden),
                                        if (icons) 10 else 11,
                                        if (income) pal.income else pal.expense,
                                        Medium,
                                    )
                            }
                        }
                    }
                }
            }
        }
    }
}
