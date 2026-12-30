package app.shizhang.pocketledger

import android.content.SharedPreferences
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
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
    if (abs(n) >= 10_000_000_000L)
        return (if (income) "+" else if (n < 0) "退" else "−") +
            String.format(java.util.Locale.ROOT, "%.1f亿", abs(n) / 1e10)
    val value = if (abs(n) >= 1_000_000L || n % 100 == 0L) compact(abs(n)) else decimal(abs(n))
    return (if (income) "+" else if (n < 0) "退" else "−") + value
}

internal class CalendarDisplay(private val prefs: SharedPreferences) {
    var mode by mutableIntStateOf(prefs.getInt("RZCalendarAmounts", 0).takeIf { it in 0..2 } ?: 0)
        private set
    var icons by mutableStateOf(prefs.getBoolean("RZCalendarIcons", false))
        private set

    fun select(amounts: Int = mode, showIcons: Boolean = icons) {
        if (amounts !in 0..2 || amounts == mode && showIcons == icons) return
        prefs.edit().putInt("RZCalendarAmounts", amounts).putBoolean("RZCalendarIcons", showIcons).apply()
        mode = amounts
        icons = showIcons
    }
}

internal data class CalendarRows(
    val height: Float, val numberY: Float, val number: Int, val iconY: Float, val side: Float,
    val amountY: Float, val line: Int, val scroll: Boolean,
) {
    val calendarIconY get() = iconY + side * .5f
}

internal fun calendarRows(viewport: Float, cell: Float, weeks: Int, both: Boolean, icons: Boolean): CalendarRows {
    val fit = (viewport - 4) / weeks
    val scroll = fit < if (icons) (if (both) 58 else 52) else (if (both) 50 else 46)
    val h = if (scroll) (if (both) 70f else 64f) else min(96f, fit)
    if (!icons) {
        val number = if (h >= 54) 19 else 17
        val line = if (!both) 17 else if (h >= 54) 14 else 13
        val free = h - 2 - number - line * (if (both) 2 else 1)
        val gap = min(6f, free * .34f)
        val y = (free - gap) * .42f
        return CalendarRows(h, y, number, y + number * .5f, 0f, y + number + gap, line, scroll)
    }
    val number = if (h >= 65) 18 else 16
    val line = if (!both) 16 else if (h >= 67) 14 else 12
    val amountY = h - 3 - line * (if (both) 2 else 1)
    val side = minOf(23f, (cell - 4) * .5f, amountY - number - 1).coerceAtLeast(0f)
    return CalendarRows(h, 0f, number, (number + amountY - side) * .5f, side, amountY, line, scroll)
}

@Composable
private fun CalendarMenu(display: CalendarDisplay, width: Dp) {
    val mode = display.mode
    val icons = display.icons
    val label = listOf("收支", "支出", "收入")[mode]
    var expanded by remember { mutableStateOf(false) }
    Box {
        Row(
            Modifier.size(width, Design.action).clip(CircleShape)
                .background(if (mode != 0 || icons) pal.soft else Color.Transparent)
                .hit("月历显示，$label，${if (icons) "显示" else "隐藏"}分类图标和笔数", style = PressStyle.Key) {
                    expanded = true
                },
            horizontalArrangement = Arrangement.Center, verticalAlignment = Alignment.CenterVertically,
        ) {
            FitLabel(label, 14, pal.tint, Medium)
            Space(4)
            Glyph("ChevronDown", 11, pal.tint)
        }
        DropdownMenu(expanded, { expanded = false }, shape = round(14), containerColor = pal.floating) {
            listOf("收支都显示", "只看支出", "只看收入", "显示分类图标和笔数").forEachIndexed { i, name ->
                if (i == 3) Line(0)
                val checked = if (i == 3) icons else i == mode
                DropdownMenuItem(
                    text = { T(name, 16) },
                    modifier = Modifier.semantics { selected = checked },
                    leadingIcon = { if (checked) Glyph("Check", 16, pal.tint) else Space(16) },
                    trailingIcon = { if (i == 3) Glyph("Grid2X2", 16) },
                    onClick = {
                        expanded = false
                        if (i == 3) display.select(showIcons = !icons) else display.select(i)
                    },
                )
            }
        }
    }
}

@Composable
internal fun CalendarPanel(ym: YearMonth, rows: List<Bill>, date: LocalDate) {
    val s = rz
    val b = bk
    val flight = LocalFlight.current
    val display = s.calendarDisplay
    val both = display.mode == 0
    val icons = display.icons
    val days = remember(ym) { dateGrid(ym).chunked(7) }
    BoxWithConstraints(Modifier.fillMaxWidth().padding(horizontal = Design.inset).height(49.dp)) {
        val chooser = if (maxWidth >= 343.dp) 66.dp else 60.dp
        val detail = (maxWidth - chooser - 152.dp).coerceAtLeast(44.dp)
        val wide = detail >= 116.dp
        Row(Modifier.fillMaxWidth().padding(top = 4.dp), verticalAlignment = Alignment.CenterVertically) {
            Row(Modifier.widthIn(max = detail).height(44.dp).hit("查看本月明细，${rows.size} 笔") {
                s.open("list", item = ListFilter("本月明细", rows.map { it.id }.toSet()))
            }, verticalAlignment = Alignment.CenterVertically) {
                FitLabel(if (wide) "本月明细" else "明细", 19, pal.ink, Bold, Modifier.width(if (wide) 82.dp else 42.dp))
                FitLabel("· ${rows.size} 笔", 14, pal.muted, Medium)
            }
            Space(8)
            CalendarMenu(display, chooser)
            Spacer(Modifier.weight(1f))
            IconTap("ChevronLeft", "上个月", size = 15, ink = pal.tint) { s.day = date.minusMonths(1) }
            Box(Modifier.size(44.dp).hit("今天", style = PressStyle.Key) { s.day = LocalDate.now() },
                contentAlignment = Alignment.Center) { FitLabel("今天", 15, pal.tint, Medium) }
            IconTap("ChevronRight", "下个月", size = 15, ink = pal.tint) { s.day = date.plusMonths(1) }
        }
    }
    Row(Modifier.fillMaxWidth().padding(horizontal = Design.inset).height(24.dp),
        verticalAlignment = Alignment.CenterVertically) {
        for (d in "一二三四五六日") FitLabel(d.toString(), 13, pal.muted, modifier = Modifier.weight(1f), align = TextAlign.Center)
    }
    Gap(3)
    BoxWithConstraints(Modifier.fillMaxSize().padding(horizontal = Design.inset)) {
        val layout = calendarRows(maxHeight.value, maxWidth.value / 7 - 3, days.size, both, icons)
        val scroll = flight?.gridScroll ?: rememberScrollState()
        val d = LocalDensity.current
        val viewport = maxHeight
        val today = LocalDate.now()
        LaunchedEffect(flight?.focus, flight?.destination, ym, viewport, layout) {
            if (flight == null || !flight.active) return@LaunchedEffect
            val index = days.indexOfFirst { (flight.focus ?: date) in it }
            if (index >= 0 && layout.scroll) {
                val row = with(d) { layout.height.dp.roundToPx() }
                val top = row * index
                val bottom = top + row - with(d) { viewport.roundToPx() }
                scroll.scrollTo(when {
                    top < scroll.value -> (top - with(d) { 2.dp.roundToPx() }).coerceAtLeast(0)
                    bottom > scroll.value -> bottom
                    else -> scroll.value
                })
            }
        }
        Column(Modifier.verticalScroll(scroll, enabled = layout.scroll && flight?.active != true)) {
            for (week in days) Row(Modifier.fillMaxWidth().height(layout.height.dp)) {
                for (day in week) {
                    if (day == null) {
                        Spacer(Modifier.weight(1f))
                        continue
                    }
                    val bills = b.days[day.toString()].orEmpty()
                    val sums = remember(bills) { bills.sumBills() }
                    val selected = day == date
                    Box(
                        Modifier.weight(1f).fillMaxHeight().padding(horizontal = 1.5.dp).padding(bottom = 2.dp)
                            .flightCell(day, layout.calendarIconY.dp)
                            .clip(round(14))
                            .then(if (selected) Modifier.background(pal.soft).border(1.dp, pal.tint.copy(.48f), round(14)) else Modifier)
                            .hit(day.toString()) {
                                s.day = day
                                s.tickets.filter = "全部"
                                s.calendar = false
                            },
                        contentAlignment = Alignment.TopCenter,
                    ) {
                        Box(Modifier.offset(y = layout.numberY.dp).height(layout.number.dp), contentAlignment = Alignment.Center) {
                            FitLabel(day.dayOfMonth.toString(), if (icons) 14 else 15,
                                if (selected) pal.tint else pal.ink, Semi)
                            if (day == today) Box(Modifier.offset(x = 12.dp, y = 2.dp).align(Alignment.TopCenter)
                                .size(4.dp).background(pal.tint, CircleShape))
                        }
                        if (icons && bills.isNotEmpty()) {
                            val side = layout.side.roundToInt()
                            Row(Modifier.offset(y = layout.iconY.dp).height(layout.side.dp),
                                horizontalArrangement = Arrangement.spacedBy(2.dp), verticalAlignment = Alignment.CenterVertically) {
                                Tile(bills[0].label, side, bills[0].category)
                                if (bills.size == 2) Tile(bills[1].label, side, bills[1].category)
                                if (bills.size > 2) Box(Modifier.size(layout.side.dp).background(pal.tint.copy(.11f), round(5)),
                                    contentAlignment = Alignment.Center) { FitLabel("+${bills.size - 1}", 11, pal.tint, Semi) }
                            }
                        }
                        for (income in listOf(false, true)) {
                            if (!both && income != (display.mode == 2)) continue
                            val n = if (income) sums.income else sums.expense
                            if (n == 0L) continue
                            val y = layout.amountY + if (both && income) layout.line else 0
                            val size = if (icons) (if (layout.line <= 12) 10 else 11) else if (layout.line >= 14) 12 else 11
                            Box(Modifier.offset(y = y.dp).height(layout.line.dp), contentAlignment = Alignment.Center) {
                                AmountText(calendarNumber(n, income, b.hidden), size,
                                    if (income) pal.income else pal.expense, Medium)
                            }
                        }
                    }
                }
            }
            Gap(4)
        }
    }
}
