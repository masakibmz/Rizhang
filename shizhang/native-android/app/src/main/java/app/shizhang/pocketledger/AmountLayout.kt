package app.shizhang.pocketledger

import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.text.BasicText
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.em
import androidx.compose.ui.unit.sp

// Search in eighths of an sp. All probes run during the same measure pass.
// No minimum percentage: narrow secondary amounts can be much wider than a receipt.
internal inline fun fittingSize(preferred: Int, fits: (Float) -> Boolean): Float {
    if (fits(preferred.toFloat())) return preferred.toFloat()
    var low = 1
    var high = preferred * 8
    while (high - low > 1) {
        val mid = (high + low) / 2
        if (fits(mid / 8f)) low = mid else high = mid
    }
    return low / 8f
}

@Composable
fun AmountText(
    text: String,
    size: Int,
    color: Color = pal.ink,
    weight: FontWeight = Bold,
    modifier: Modifier = Modifier,
    align: TextAlign? = null,
) = FittedLine(text, size, color, weight, modifier, align)

// Short labels next to a price, or inside a fixed-height control, share the
// same measured baseline space. Free-flowing copy still follows system scale.
@Composable
fun FitLabel(
    text: String,
    size: Int,
    color: Color = pal.ink,
    weight: FontWeight = FontWeight.Normal,
    modifier: Modifier = Modifier,
    align: TextAlign? = null,
) = FittedLine(text, size, color, weight, modifier.heightIn(max = (size * 1.65f).dp), align)

@Composable
private fun FittedLine(
    text: String,
    size: Int,
    color: Color,
    weight: FontWeight,
    modifier: Modifier,
    align: TextAlign?,
) {
    val measurer = rememberTextMeasurer()
    val density = LocalDensity.current
    val style =
        TextStyle(
            fontWeight = weight,
            fontFeatureSettings = "tnum",
            letterSpacing = (-.009).em,
            textAlign = align ?: TextAlign.Start,
        )
    // Propagate minimums so right/centre alignment also works in a weighted column.
    BoxWithConstraints(modifier, propagateMinConstraints = true) {
        val bounds = constraints
        if (bounds.maxWidth == 0 || bounds.maxHeight == 0) return@BoxWithConstraints
        val fitted =
            remember(text, size, style, bounds, density, measurer) {
                fittingSize(size) { probe ->
                    // Measure unbounded. A constrained result's size can conceal an overflow.
                    val layout =
                        measurer.measure(
                            text = text,
                            style = style.copy(fontSize = probe.sp),
                            softWrap = false,
                            maxLines = 1,
                        )
                    layout.size.width <= bounds.maxWidth && layout.size.height <= bounds.maxHeight
                }
            }
        BasicText(
            text,
            style = style.copy(fontSize = fitted.sp, color = color),
            softWrap = false,
            maxLines = 1,
            overflow = TextOverflow.Visible,
        )
    }
}
