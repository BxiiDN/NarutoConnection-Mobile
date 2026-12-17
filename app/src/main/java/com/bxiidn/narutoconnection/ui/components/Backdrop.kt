package com.bxiidn.narutoconnection.ui.components

import android.graphics.BitmapFactory
import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.drawWithContent
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.BlendMode
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.CompositingStrategy
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.layout.ContentScale
import com.bxiidn.narutoconnection.ui.theme.Nsc
import java.io.File
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.sin
import kotlin.random.Random

private class Ember(val x: Float, val y: Float, val size: Float, val speed: Float, val sway: Float, val hot: Float)

/** Dark backdrop with a warm glow from the lower right and rising embers. Original artwork, drawn in code. */
@Composable
fun EmberBackground(animate: Boolean, modifier: Modifier = Modifier) {
    val embers = remember {
        val r = Random(7)
        List(54) { Ember(0.35f + 0.65f * (1f - r.nextFloat() * r.nextFloat()), r.nextFloat(), 1.2f + r.nextFloat() * 3.4f, 0.4f + r.nextFloat(), r.nextFloat(), r.nextFloat()) }
    }
    if (animate) {
        val t = rememberInfiniteTransition(label = "embers")
        val phase by t.animateFloat(0f, 1f, infiniteRepeatable(tween(26_000, easing = LinearEasing), RepeatMode.Restart), label = "phase")
        Canvas(modifier.fillMaxSize()) { embers(embers, phase) }
    } else Canvas(modifier.fillMaxSize()) { embers(embers, 0.3f) }
}

private fun DrawScope.embers(list: List<Ember>, phase: Float) {
    drawRect(Nsc.Black)
    val w = size.width; val h = size.height
    drawRect(Brush.radialGradient(listOf(Color(0xFF4A1E0C), Color(0xFF221009), Color.Transparent), Offset(w * 1.02f, h * 0.98f), w * 0.62f))
    drawRect(Brush.radialGradient(listOf(Color(0x332B1B14), Color.Transparent), Offset(w * 0.95f, h * 0.25f), w * 0.30f))
    for (e in list) {
        // Whole-number speeds keep the loop seamless when the phase wraps.
        val travel = if (e.speed > 0.9f) 2 else 1
        val y = ((e.y - phase * travel) % 1f + 1f) % 1f
        val x = e.x + 0.012f * sin((phase * 2f * travel + e.sway) * 2f * PI.toFloat())
        val c = Offset(x * w, y * h)
        val a = (0.25f + 0.65f * e.hot) * (y * 2.2f).coerceAtMost(1f)
        val col = if (e.hot > 0.6f) Color(0xFFFFA64A) else Color(0xFFE8481C)
        val s = e.size * density * 0.55f
        drawCircle(Brush.radialGradient(listOf(col.copy(alpha = a * 0.40f), Color.Transparent), c, s * 4f), s * 4f, c)
        val d = Offset(cos(e.sway * 6f) * s * 0.9f, -s * 1.1f)
        drawLine(col.copy(alpha = a), c - d, c + d, strokeWidth = s * 0.8f, cap = StrokeCap.Round)
    }
}

/**
 * Right-hand art of the Home screen. Default: an original "ember gate", a burning ring with flame tongues.
 * If the user picked an image on this device ([custom]), that image is shown instead and fades out to the left.
 */
@Composable
fun HeroArt(custom: File?, version: Int, modifier: Modifier = Modifier) {
    val bmp = remember(custom, version) { custom?.takeIf { it.isFile }?.let { decodeScaled(it, 1800) } }
    Box(modifier, contentAlignment = Alignment.CenterEnd) {
        if (bmp != null) {
            Image(
                bmp.asImageBitmap(), contentDescription = "Gambar latar pilihan Anda", contentScale = ContentScale.Crop, alignment = Alignment.Center,
                modifier = Modifier.fillMaxSize().graphicsLayer { compositingStrategy = CompositingStrategy.Offscreen }.drawWithContent {
                    drawContent()
                    drawRect(Brush.horizontalGradient(0f to Color.Transparent, 0.45f to Color.Black), blendMode = BlendMode.DstIn)
                },
            )
        } else Canvas(Modifier.fillMaxSize()) { emberGate() }
    }
}

private fun DrawScope.emberGate() {
    val c = Offset(size.width * 0.60f, size.height * 0.50f)
    val r = size.minDimension * 0.34f
    drawCircle(Brush.radialGradient(listOf(Color(0x88FF6A1A), Color(0x33EE2428), Color.Transparent), c, r * 2.1f), r * 2.1f, c)
    // Three layers of flame tongues leaning clockwise; each tongue is one closed curve from the ring outwards.
    val layers = listOf(Triple(30, 0.78f, Color(0xFFB3200F)), Triple(26, 0.54f, Color(0xFFF2551A)), Triple(22, 0.32f, Color(0xFFFFB04D)))
    layers.forEachIndexed { li, (n, len, col) ->
        val rnd = Random(40 + li)
        for (k in 0 until n) {
            val a = (k + rnd.nextFloat() * 0.6f) / n * 2f * PI.toFloat()
            val half = PI.toFloat() / n * 1.5f
            val up = 1f - 0.35f * sin(a)                              // flames rise: longer towards the top
            val l = r * len * (0.55f + 0.6f * rnd.nextFloat()) * up
            val lean = 0.30f + 0.22f * rnd.nextFloat()
            fun at(ang: Float, rad: Float) = Offset(c.x + cos(ang) * rad, c.y + sin(ang) * rad - (rad - r).coerceAtLeast(0f) * 0.35f)
            val p0 = at(a - half, r * 0.97f); val p1 = at(a + half, r * 0.97f); val tip = at(a + lean, r + l)
            val q0 = at(a - half * 0.4f, r + l * 0.55f); val q1 = at(a + half + lean * 0.3f, r + l * 0.35f)
            val path = Path().apply {
                moveTo(p0.x, p0.y); quadraticTo(q0.x, q0.y, tip.x, tip.y); quadraticTo(q1.x, q1.y, p1.x, p1.y); close()
            }
            drawPath(path, Brush.radialGradient(listOf(col.copy(alpha = 0.85f), col.copy(alpha = 0.42f), col.copy(alpha = 0.04f)), c, r * (1.15f + len)))
        }
    }
    drawCircle(Nsc.Black, r * 0.985f, c)
    drawCircle(Brush.radialGradient(0.0f to Color(0xFF0B0A0B), 0.72f to Color(0xFF150C09), 1f to Color(0xFF6A250E), center = c, radius = r), r, c)
    drawCircle(Color(0xFFFFC27A), r, c, style = androidx.compose.ui.graphics.drawscope.Stroke(r * 0.018f))
    drawCircle(Color(0x66FF6A1A), r * 1.02f, c, style = androidx.compose.ui.graphics.drawscope.Stroke(r * 0.06f))
    // Inside the gate: the two linked rings of this launcher ("connection").
    val s = androidx.compose.ui.graphics.drawscope.Stroke(r * 0.055f)
    val dx = r * 0.24f; val rr = r * 0.36f
    drawCircle(Nsc.Orange, rr, c + Offset(-dx, 0f), style = s)
    drawCircle(Nsc.Text, rr, c + Offset(dx, 0f), style = s)
    val box = androidx.compose.ui.geometry.Size(rr * 2, rr * 2)
    drawArc(Nsc.Orange, -75f, 50f, false, Offset(c.x - dx - rr, c.y - rr), box, style = s)     // over-under crossing
}

private fun decodeScaled(f: File, maxEdge: Int) = runCatching {
    val o = BitmapFactory.Options().apply { inJustDecodeBounds = true }
    BitmapFactory.decodeFile(f.path, o)
    var s = 1
    while (maxOf(o.outWidth, o.outHeight) / (s * 2) >= maxEdge) s *= 2
    BitmapFactory.decodeFile(f.path, BitmapFactory.Options().apply { inSampleSize = s })
}.getOrNull()
