package app.shizhang.pocketledger

import android.graphics.*
import androidx.compose.ui.graphics.toArgb
import kotlin.math.*

// Coordinates are points (dp). Scale the canvas once, including strokes and depth.
internal class ReportPainter(private val graph: ReportMotion, palette: Palette) {
    private val w = graph.w
    private val h = graph.h
    private val zoom = h / 280
    private val muted = palette.muted.toArgb()
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG)
    private val iconPaint = Paint(Paint.ANTI_ALIAS_FLAG or Paint.FILTER_BITMAP_FLAG).apply {
        colorFilter = PorterDuffColorFilter(Color.WHITE, PorterDuff.Mode.SRC_IN)
    }
    private val icons = androidx.compose.runtime.mutableStateMapOf<String, Bitmap?>()
    private val iconRect = RectF()
    private val path = Path()
    private val flat = Ribbon()
    private val sector = Sector()
    private val ticks = Path()
    private val track = Path()
    private val guides = Path()

    init {
        track.addCircle((w / 2).toFloat(), (h / 2).toFloat(), (102 * zoom).toFloat(), Path.Direction.CW)
        for (i in 0 until 96) {
            val a = i * CIRCLE / 96
            ticks.moveTo((w / 2 + 130 * zoom * sin(a)).toFloat(), (h / 2 - 130 * zoom * cos(a)).toFloat())
            ticks.lineTo((w / 2 + 133 * zoom * sin(a)).toFloat(), (h / 2 - 133 * zoom * cos(a)).toFloat())
        }
        for (i in 0..4) {
            val y = (h - PLOT_BOTTOM - i * (h - PLOT_TOP - PLOT_BOTTOM) * .25).toFloat()
            guides.moveTo(3f, y)
            guides.lineTo(w.toFloat() - 3, y)
        }
    }

    suspend fun bind(state: RzState) {
        val marks = state.library.dict("marks")
        for (p in graph.pieces.toList()) if (p.key !in icons) {
            val mark = marks.str(standard(p.key))
            icons[p.key] = state.art.load("art/rz-$mark.png") ?: state.art.load("ui/$mark.png")
                ?: state.art.load("ui/Grid2X2.png")
        }
    }

    private fun ink(color: Int, alpha: Double, width: Double = 0.0): Paint {
        paint.style = if (width > 0) Paint.Style.STROKE else Paint.Style.FILL
        paint.strokeWidth = width.toFloat()
        paint.color = color
        paint.alpha = (255 * alpha).roundToInt().coerceIn(0, 255)
        return paint
    }

    private fun arc(s: Ribbon, a: Double, b: Double, edge: Double) {
        if (s.radius == 0.0 || s.bend < .002) {
            path.lineTo(s.px(b, edge).toFloat(), s.py(b, edge).toFloat())
            return
        }
        val r = s.fit * (s.radius + edge)
        path.arcTo((s.x - r).toFloat(), (s.y - r).toFloat(), (s.x + r).toFloat(), (s.y + r).toFloat(),
            Math.toDegrees(s.angle(a) - PI / 2).toFloat(), Math.toDegrees((b - a) * s.bend).toFloat(), false)
    }

    private fun quad(s: Ribbon, u: Double, v: Double, x: Double, y: Double) {
        path.quadTo(s.px(u, v).toFloat(), s.py(u, v).toFloat(), s.px(x, y).toFloat(), s.py(x, y).toFloat())
    }

    private fun sectorPath(s: Ribbon, from: Double, to: Double, lift: Double) = with(sector) {
        set(s, from, to, lift, zoom)
        path.rewind()
        path.moveTo(s.px(u, outer - a).toFloat(), s.py(u, outer - a).toFloat())
        quad(s, u, outer, u + a / outRate, outer)
        arc(s, u + a / outRate, v - b / outRate, outer)
        quad(s, v, outer, v, outer - b)
        path.lineTo(s.px(v, inner + b).toFloat(), s.py(v, inner + b).toFloat())
        quad(s, v, inner, v - b / inRate, inner)
        arc(s, v - b / inRate, u + a / inRate, inner)
        quad(s, u, inner, u, inner + b)
        path.close()
    }

    fun draw(canvas: Canvas) = with(graph) {
        val u = phase(clock.position, .015, .79)
        if (dial > 0) {
            canvas.drawPath(track, ink(muted, (if (empty) .14 else .035) * dial, 44 * zoom))
            canvas.drawPath(ticks, ink(muted, .34 * dial, 1.45 * zoom))
        }
        if (graph.guides > 0) {
            canvas.drawPath(this@ReportPainter.guides, ink(muted, .18 * graph.guides, .65))
            if (zero.value < graph.h - PLOT_TOP - PLOT_BOTTOM - .5) {
                val y = (PLOT_TOP + zero.value).toFloat()
                canvas.drawLine(3f, y, graph.w.toFloat() - 3, y, ink(muted, .45 * graph.guides, 1.0))
            }
        }
        for (j in frames.indices) {
            val main = j == target.cursor
            val column = target.columns[j]
            if (main && !empty && u < 1 && column.keys.isNotEmpty()) continue
            val frame = frames[j]
            var alpha = frame.rise
            if (main && !empty && column.keys.isEmpty()) alpha *= phase(u, .90, 1.0)
            val bh = frame.height * alpha
            if (alpha <= 0 || bh < .1) continue
            val y = frame.y + if (column.amount >= 0) frame.height - bh else 0.0
            flat.flat(frame.x, y + bh * .5, frame.width, bh)
            if (column.keys.isEmpty()) {
                val r = min(7.0, bh * .5).toFloat()
                canvas.drawRoundRect(flat.left.toFloat(), y.toFloat(), flat.right.toFloat(), (y + bh).toFloat(),
                    r, r, ink(muted, alpha * if (main) .65 else .24))
            }
            var pos = 0.0
            for (i in column.keys.indices) {
                val end = pos + column.shares[i]
                sectorPath(flat, pos, end, 0.0)
                canvas.drawPath(path, ink(column.keys[i].color.toArgb(), alpha * if (main) 1.0 else .53))
                if (sector.seam > 0) canvas.drawPath(path, ink(Color.WHITE, .32 * alpha * sector.seam, .35))
                pos = end
            }
        }
        if (u >= 1 || (empty && u > 0)) return
        val blend = phase(u, .12, .98)
        for (i in pieces.indices) {
            val p = pieces[i]
            if (p.to <= p.from) continue
            val alpha = if (destination.keys.isEmpty()) p.opacity.value * (1 - phase(u, .9, 1.0))
                else interpolate(p.opacity.value, if (p.column > 0) 1.0 else 0.0, blend)
            if (alpha <= 0) continue
            sectorPath(band, p.from, p.to, p.lift.value)
            canvas.save()
            canvas.translate(0f, (2.4 * (1 - u) * zoom).toFloat())
            canvas.drawPath(path, ink(p.color.toArgb(), .72 * (1 - u) * alpha))
            canvas.restore()
            canvas.drawPath(path, ink(p.color.toArgb(), alpha))
            if (sector.seam > 0) canvas.drawPath(path,
                ink(Color.WHITE, alpha * .32 * sector.seam, interpolate(1.15, .35, u)))
        }
        if (graph.icons <= 0) return
        for (i in pieces.indices) {
            val p = pieces[i]
            val room = (p.to - p.from) * CIRCLE * 102
            val alpha = phase(room, 13.0, 18.0) * p.opacity.value * graph.icons
            if (alpha <= 0) continue
            val image = this@ReportPainter.icons[p.key] ?: continue
            val half = graph.h * .035 * min(1.0, room / 24) * (1 + .11 * p.lift.value)
            val a = (p.from + p.to) * .5
            val v = p.lift.value * 3.4 * zoom * (1 - u)
            val x = band.px(a, v)
            val y = band.py(a, v)
            iconRect.set((x - half).toFloat(), (y - half).toFloat(), (x + half).toFloat(), (y + half).toFloat())
            iconPaint.alpha = (alpha * 255).roundToInt()
            canvas.drawBitmap(image, null, iconRect, iconPaint)
        }
    }
}
