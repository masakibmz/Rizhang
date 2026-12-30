package app.shizhang.pocketledger

import kotlin.math.*

internal const val WalletHeading = 36
internal fun walletSummary(space: Float) = (space * .21f).roundToInt().coerceIn(128, 142)
internal fun walletDelay(i: Int, last: Int, expand: Boolean): Int {
    val ordinal = min(8, i)
    return 9 * if (expand) ordinal else min(8, last) - ordinal
}
internal fun walletPeek(face: Float, mini: Float) = 1 - phase(face + mini, .04f, .44f)
internal fun walletFull(face: Float) = phase(face, .45f, .96f)

internal const val PassRatio = 1.605f
internal const val SeatCrossing = Motion.tap * 1f / (Motion.tap + Motion.settle)

internal data class StackPose(
    val dx: Float = 0f,
    val y: Float = 0f,
    val scale: Float = 1f,
    val roll: Float = 0f,
    val alpha: Float = 1f,
    val depth: Float = 0f,
    val face: Float = 1f,
    val lift: Float = 0f,
    val pitch: Float = 0f,
    val yaw: Float = 0f,
) {
    fun blend(b: StackPose, t: Float) =
        StackPose(
            mix(dx, b.dx, t),
            mix(y, b.y, t),
            mix(scale, b.scale, t),
            mix(roll, b.roll, t),
            mix(alpha, b.alpha, t),
            mix(depth, b.depth, t),
            mix(face, b.face, t),
            mix(lift, b.lift, t),
            mix(pitch, b.pitch, t),
            mix(yaw, b.yaw, t),
        )
}

// A folded stack is read from the front towards the back, wrapping at index 0.
// A grid instead follows the underlying row-major account order. Preview and
// persistence must use precisely the same mapping.
internal class WalletOrder(val size: Int, val front: Int, val grid: Boolean) {
    fun rank(index: Int) = if (grid) index else Math.floorMod(front - index, size)

    fun index(rank: Int) = if (grid) rank else Math.floorMod(front - rank, size)

    fun slot(original: Int, from: Int, to: Int): Int {
        val r = rank(original)
        val a = rank(from)
        val b = rank(to)
        return index(
            when {
                r == a -> b
                r in b until a -> r + 1
                r > a && r <= b -> r - 1
                else -> r
            }
        )
    }

    fun target(from: Int, previous: Int, travel: Float, band: Float, peers: Int): Int {
        val depth = rank(from) + travel / max(1f, band)
        if (abs(depth - rank(previous)) < .58f) return previous
        return index(depth.roundToInt().coerceIn(0, min(peers, size - 1)))
    }

    fun focus(to: Int, peers: Int) = if (grid) front else index(max(0, rank(to) - peers))

    fun reordered(names: List<String>, from: Int, to: Int): List<String> =
        List(size) { names[slot(it, to, from)] }
}

internal class WalletLayout(val width: Float, val room: Float, val count: Int) {
    val full = (width - 2 * Design.inset.value).coerceAtLeast(1f)
    val minHeight = width * .74f / PassRatio
    private val rows =
        when {
            count <= 1 -> 0
            count > 2 && room - minHeight >= 104 -> 2
            else -> 1
        }
    val span =
        if (rows == 0) full
        else min(full, max(width * .74f, (room - 20 - 55 * rows) * PassRatio))
    val h = span / PassRatio
    val stride = max(135f, span * .78f)
    private val minimal = .043f * h * .5f + 23 * span / full
    val peers = if (count >= 4 && room - h >= 3 * minimal + 4) 3 else rows
    val band =
        when (peers) {
            0 -> 0f
            3 -> max(minimal, min(74f, (room - h) * .29f))
            else -> max(42f, min(width * .166f, (room - h - 20) / peers))
        }
    val tilt = if (peers > 0) fraction((band - 27) / 37) else 1f
    val top =
        when (peers) {
            3 -> min(22f, (room - h - 3 * band) * .42f)
            else -> max(9f, min(if (peers == 2) 24f else 42f, (room - h - peers * band) * .32f))
        }
    val base = top + peers * band + h * .5f
    private val available = (band - .043f * h * .5f) * full / span
    val heading = if (peers == 0) 30f else (available * .49f).coerceIn(11.5f, 26f)
    val logo = if (peers == 0) 32f else (available * .68f).coerceIn(18f, 32f)
    val gap = if (width >= 390) 12f else 10f
    val mini = (full - gap).coerceAtLeast(1f) / 2
    val rowHeight = mini / PassRatio + gap
    val maxGridScroll = max(0f, ((count + 1) / 2) * rowHeight - room)

    // Keep the selected card fully visible, retaining the existing scroll
    // position if it already fits. Only the grid moves under the toolbar.
    fun revealRow(index: Int, scroll: Float): Float {
        val y = (index / 2) * rowHeight
        val bottom = y + rowHeight - gap
        return scroll.coerceIn(min(y, bottom - room), y).coerceIn(0f, maxGridScroll)
    }

    fun wrap(i: Int) = Math.floorMod(i, max(1, count))

    fun anchor(p: Float) = floor(p + .5f).toInt()

    private fun angle(rank: Int) =
        tilt *
            when (rank) {
                1 -> .045f
                2 -> -.047f
                3 -> .017f
                else -> 0f
            }

    fun grid(i: Int, scroll: Float) =
        StackPose(
            (if (i % 2 == 0) -1 else 1) * (mini + gap) * .5f,
            (i / 2) * rowHeight + mini / PassRatio * .5f - scroll,
            mini / full, face = 0f,
        )

    fun foldBoundary(depth: Int, x: Float): Float {
        val height = full / PassRatio
        if (depth !in 1..peers) return height
        val p = pose(wrap(-depth), 0f)
        val q = pose(wrap(1 - depth), 0f)
        val angle = p.roll - q.roll
        val y = (-height * q.scale * .5f + sin(q.roll) * (p.dx - q.dx) - cos(q.roll) * (p.y - q.y)) / p.scale
        return height * .5f + (y - x * sin(angle)) / cos(angle)
    }

    fun gridTarget(x: Float, y: Float, old: Int): Int {
        val col = (x - mini / 2) / (mini + gap)
        val row = (y - mini / PassRatio / 2) / rowHeight
        val c = if (abs(col - old % 2) < .56f) old % 2 else if (col > .5f) 1 else 0
        val r = if (abs(row - old / 2) < .56f) old / 2 else row.roundToInt()
        return min(count - 1, r.coerceIn(0, (count - 1) / 2) * 2 + c)
    }

    fun pose(index: Int, position: Float, grip: Float = 0f, motion: Boolean = true): StackPose {
        if (count <= 1) return StackPose(y = base, scale = span / full)
        val v = if (motion) position else anchor(position).toFloat()
        val p = if (count >= 3) v else v.coerceIn(0f, 1f)
        val t = p - floor(p)
        val f = smooth(t)
        val a = wrap(floor(p).toInt())
        val b = wrap(a + 1)
        val r = wrap(a - index)
        val q = wrap(b - index)
        val depth = mix(min(peers, r).toFloat(), min(peers, q).toFloat(), f)
        val opacity =
            when {
                r > peers -> if (q <= peers) phase(t, .24f, .44f) else 0f
                q > peers -> 1 - phase(t, .03f, .24f)
                else -> 1f
            }
        var roll = if (motion) mix(angle(r), angle(q), f) else 0f
        var dx = span * .54f * sin(roll)
        var y = base - depth * band
        var face = 1 - smooth(depth / .72f)
        var lift = 0f
        if (t > 0 && (index == a || index == b)) {
            val arc = sin(PI.toFloat() * t)
            lift = arc * (.5f + .5f * arc)
            val side = if (index == a) -1 else 1
            dx = mix(dx, side * span * .552f, lift)
            if (index == b) y = mix(y, base - 9, lift)
            roll = mix(roll, side * .095f - .023f * grip.coerceIn(-1f, 1f), lift)
            face = max(face, phase(lift, .08f, .68f))
        }
        return StackPose(
            dx + (p - v) * stride,
            y,
            span / full * (1 - .043f * depth),
            roll,
            opacity,
            depth,
            face,
            lift,
        )
    }

    // Cross behind the nearer cards only once the entire pass is clear.
    fun placeBehind(raised: StackPose, target: StackPose, t: Float): StackPose {
        val depth = target.depth.roundToInt()
        var y = raised.y
        for (d in 0 until depth) {
            val q = pose(wrap(-d), 0f)
            val edge = q.y - .5f * full / PassRatio * q.scale *
                (cos(q.roll) + PassRatio * abs(sin(q.roll)))
            y = min(y, edge - .5f * full / PassRatio * target.scale - 6f)
        }
        val clear = target.copy(y = y, roll = 0f, lift = .5f, face = 1f)
        return if (t < SeatCrossing) raised.blend(clear, phase(t, 0f, SeatCrossing))
        else clear.blend(target, phase(t, SeatCrossing, 1f))
    }

    fun drag(start: Float, delta: Float): Float {
        if (count < 2) return 0f
        if (count >= 3)
            return (start - delta / stride).coerceIn(anchor(start) - 1f, anchor(start) + 1f)
        val excess = (start - fraction(start)) * stride
        var raw = start * stride - delta
        if (excess * delta >= 0f && abs(delta) <= abs(excess)) return raw / stride
        if (excess * delta < 0f) raw += excess * abs(excess) / max(.001f, 14 - abs(excess))
        val bounded = raw.coerceIn(0f, stride)
        val extra = raw - bounded
        return (bounded + extra * 14 / (14 + abs(extra))) / stride
    }

    fun landing(start: Float, position: Float, speed: Float, pending: Int): Int {
        val seat = anchor(start)
        if (abs(start - seat) > .001f) {
            val travel = position - start
            if (abs(travel) * stride < 7) return pending
            if ((position - seat) * travel <= 0) return seat
        }
        val dir = if (position < seat) -1 else 1
        val distance = abs(position - seat) * stride
        val threshold = min(38f, width * .09f)
        val assist = (dir * speed * .11f).coerceIn(-.35f * stride, threshold)
        val next = if (distance >= 7 && distance + assist >= threshold) seat + dir else seat
        return if (count < 3) next.coerceIn(0, max(0, count - 1)) else next
    }

    fun arrivalSeat(index: Int, grid: Boolean, time: Float): StackPose {
        val end = if (grid) grid(index, 0f) else pose(index, 0f)
        if (time < CardContact || time >= CardArrivalEnd || index == 0) return end
        val dt = time - CardContact
        if (grid) return gridImpact(end, grid(0, 0f), mini, gap, dt)
        val t = fraction((dt - .015f * end.depth) / .335f)
        val q = t * 8.7f
        val y = 2.6f * exp(-.44f * end.depth) * q * exp(1 - q) * (1 - phase(t, .76f, 1f))
        return end.copy(y = end.y + y, scale = end.scale - y * .0009f)
    }
}

internal class CardGlide(val start: Float, val target: Int, speed: Float, stride: Float) {
    val duration = (160 + 180 * min(1f, abs(target - start))).roundToInt()
    private val slope =
        if ((target - start) * speed > 0)
            min(5.6f, abs(speed) * duration / 1000 / stride / max(.001f, abs(target - start)))
        else 0f

    private fun curve(t: Float) = 1 - (1 + (5.6f - slope) * t) * exp(-5.6f * t)

    fun at(t: Float) = mix(start, target.toFloat(), fraction(curve(t) / curve(1f)))

    fun landed(t: Float) = (1 - t) * duration <= 10 && abs(at(t) - target) <= .01f
}

// The first quarter revolution is edge-on. Keep rear cards at their actual
// stack depth up to that point, in both directions and on interrupted turns.
internal fun turnSpin(progress: Float) = phase(progress, .125f, .86f)

internal fun turnAboveDeck(source: StackPose, progress: Float) =
    source.depth == 0f || turnSpin(progress) >= .25f

// Keep deck and overlay coordinates identical at the first edge-on frame,
// even when a horizontal dismissal would normally shift the underlying page.
internal fun deckRetreat(source: StackPose, progress: Float): Float =
    if (source.depth > 0f) phase(turnSpin(progress), .25f, 1f) else progress

internal fun turnPose(source: StackPose, dest: Float, p: Float): StackPose {
    val t = fraction(p)
    val a = sin(PI.toFloat() * t)
    val lift = phase(t, .058f, .955f)
    return source.copy(
        dx = source.dx * (1 - phase(t, .055f, .91f)),
        y = mix(source.y, dest, lift) - a * 8 - sin(PI.toFloat() * phase(t, 0f, .52f)) * 14,
        scale =
            mix(source.scale, 1f, phase(t, .13f, .946f)) *
                (1 - .014f * sin(PI.toFloat() * fraction(t / .135f)) + .025f * a),
        roll = source.roll * (1 - phase(t, .05f, .68f)),
        pitch = -.085f * sin(2 * PI.toFloat() * t),
        yaw = (if (source.dx < 0) -1 else 1) * 2 * PI.toFloat() * turnSpin(t),
        lift = a,
        face = mix(source.face, 1f, phase(t, .34f, .46f)),
    )
}
