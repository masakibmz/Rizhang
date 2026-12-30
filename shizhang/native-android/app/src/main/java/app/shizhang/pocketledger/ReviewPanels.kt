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
import androidx.compose.ui.unit.*
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*

@Composable
internal fun TransferCard(title: String, info: String, icon: String, action: () -> Unit) {
    CardBox(label = title, onClick = action) {
        Row(
            Modifier.padding(16.dp).heightIn(min = 43.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Glyph(icon, 22, pal.tint)
            Space(14)
            Column(Modifier.weight(1f)) {
                T(title, 16, pal.ink, Semi)
                Gap(3)
                T(info, 13, pal.muted, lines = 2)
            }
            Glyph("ChevronRight", 16, pal.muted)
        }
    }
    Gap(10)
}

internal data class Difference(val title: String, val review: ImportReview, val list: List<Bill>)

@Composable
internal fun DifferenceScreen(diff: Difference) {
    val b = bk
    Column(Modifier.fillMaxSize()) {
        SheetHeader(diff.title)
        LazyColumn(
            contentPadding = PaddingValues(Design.inset),
            verticalArrangement = Arrangement.spacedBy(10.dp),
        ) {
            items(diff.list, key = { it.id }) { row ->
                val old = diff.review.matchedReturns[row.id] ?: diff.review.snapshot.byId[row.id]
                CardBox {
                    for ((source, value) in listOf("本机" to old, "文件" to row)) {
                        if (value == null) continue
                        MoneyOption(source + " · " + b.label(value), money(value.amount, b.hidden))
                        T(
                            value.date + "  " + value.accountText(b),
                            13,
                            pal.muted,
                            modifier = Modifier.padding(horizontal = 16.dp),
                            lines = 3,
                        )
                        if (value.note.isNotBlank())
                            T(
                                value.note,
                                14,
                                pal.ink,
                                modifier = Modifier.padding(horizontal = 16.dp),
                                lines = 12,
                            )
                        Gap(10)
                        if (source == "本机") Line()
                    }
                }
            }
        }
    }
}
