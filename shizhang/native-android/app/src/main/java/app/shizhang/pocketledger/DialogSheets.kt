package app.shizhang.pocketledger

import androidx.compose.foundation.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.text.BasicText
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.platform.LocalFocusManager
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.*

internal val Choice.compact
    get() = !tiles && list.size in 1..8

// Keyboard Done and the visible button can arrive in the same frame.
internal fun RzState.completeSheet(page: Route, done: () -> Unit) {
    if (!busy && stack.lastOrNull() === page) {
        pop()
        done()
    }
}

@Composable
private fun PromptPanel(title: String, content: @Composable ColumnScope.() -> Unit) {
    Column(
        Modifier.fillMaxWidth()
            .verticalScroll(rememberScrollState())
            .padding(start = Design.inset, end = Design.inset, bottom = 18.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Gap(8)
        Box(Modifier.size(35.dp, 4.dp).background(pal.muted.copy(.26f), CircleShape))
        Gap(20)
        BasicText(
            title,
            style =
                TextStyle(
                    color = pal.ink,
                    fontSize = 19.sp,
                    fontWeight = Bold,
                    textAlign = TextAlign.Center,
                ),
        )
        Gap(16)
        content()
    }
}

@Composable
fun InputSheet(spec: Input) {
    val s = rz
    val page = LocalRoute.current
    val focus = LocalFocusManager.current
    var value by rememberPage("value") { mutableStateOf(spec.initial) }
    fun confirm() {
        focus.clearFocus()
        s.completeSheet(page) { spec.save(value.trim()) }
    }
    PromptPanel(spec.title) {
        CardBox(radius = 14) {
            Field(value, spec.hint, number = spec.numeric, autofocus = true, action = ::confirm) {
                value = it
            }
        }
        Gap(18)
        Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
            CTA("取消", Modifier.weight(1f), secondary = true) { s.pop() }
            CTA("确定", Modifier.weight(1f)) { confirm() }
        }
    }
}

@Composable
fun QuestionSheet(spec: Question) {
    val s = rz
    val page = LocalRoute.current
    PromptPanel(spec.title) {
        // Multiline copy must remain scrollable, including a credit cycle's three totals.
        spec.detail.lines().forEach { line ->
            if (line.contains('¥')) {
                AmountText(line, 15, pal.ink, Medium, Modifier.fillMaxWidth(), TextAlign.Center)
            } else {
                BasicText(
                    line,
                    style =
                        TextStyle(
                            color = pal.muted,
                            fontSize = 15.sp,
                            lineHeight = 22.sp,
                            textAlign = TextAlign.Center,
                        ),
                )
            }
        }
        Gap(22)
        CTA(spec.action, danger = spec.danger) { s.completeSheet(page, spec.confirm) }
        if (spec.action != "知道了") {
            Gap(8)
            CTA("取消", secondary = true) { s.pop() }
        }
    }
}
