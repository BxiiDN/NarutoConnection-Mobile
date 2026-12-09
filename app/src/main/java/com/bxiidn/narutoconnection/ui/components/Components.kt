package com.bxiidn.narutoconnection.ui.components

import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.focus.onFocusChanged
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import com.bxiidn.narutoconnection.ui.theme.Nsc
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.sin

/** Light chakra swirl: a few rotating arcs + soft glow. Cheap enough for a launcher. */
@Composable
fun ChakraBackground(modifier: Modifier = Modifier) {
    val t = rememberInfiniteTransition(label = "chakra")
    val phase by t.animateFloat(0f, 1f, infiniteRepeatable(tween(14000, easing = LinearEasing), RepeatMode.Restart), label = "p")
    val pulse by t.animateFloat(0.85f, 1f, infiniteRepeatable(tween(2600), RepeatMode.Reverse), label = "pulse")
    Canvas(modifier.fillMaxSize()) {
        drawRect(Brush.verticalGradient(listOf(Color(0xFF0A0B12), Nsc.Black)))
        val c = Offset(size.width * 0.70f, size.height * 0.52f)
        val r = size.minDimension * 0.55f * pulse
        drawCircle(Brush.radialGradient(listOf(Nsc.Blue.copy(alpha = 0.22f), Color.Transparent), c, r), r, c)
        drawCircle(Brush.radialGradient(listOf(Nsc.Orange.copy(alpha = 0.10f), Color.Transparent), Offset(size.width * 0.15f, size.height), r), r, Offset(size.width * 0.15f, size.height))
        for (i in 0 until 5) {
            val a = (phase * 360f + i * 72f)
            val rr = r * (0.45f + i * 0.11f)
            drawArc(
                color = (if (i % 2 == 0) Nsc.Chakra else Nsc.Orange).copy(alpha = 0.16f - i * 0.02f),
                startAngle = a, sweepAngle = 110f, useCenter = false,
                topLeft = Offset(c.x - rr, c.y - rr), size = androidx.compose.ui.geometry.Size(rr * 2, rr * 2),
                style = Stroke(width = 3f + i),
            )
        }
        for (k in 0 until 18) {
            val ang = (phase * 2 * PI + k * (2 * PI / 18)).toFloat()
            val rad = r * (0.3f + (k % 5) * 0.12f)
            drawCircle(Nsc.Chakra.copy(alpha = 0.25f), 2.2f, Offset(c.x + cos(ang) * rad, c.y + sin(ang) * rad))
        }
    }
}

@Composable
fun Panel(modifier: Modifier = Modifier, title: String? = null, content: @Composable ColumnScope.() -> Unit) {
    Surface(
        modifier = modifier,
        shape = RoundedCornerShape(16.dp),
        color = Nsc.Panel.copy(alpha = 0.92f),
        border = BorderStroke(1.dp, Color.White.copy(alpha = 0.06f)),
    ) {
        Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            if (title != null) Text(title, style = MaterialTheme.typography.titleMedium, color = Nsc.Orange)
            content()
        }
    }
}

/** Button with a visible focus ring for gamepad/D-pad navigation. */
@Composable
fun NscButton(
    text: String,
    onClick: () -> Unit,
    modifier: Modifier = Modifier,
    primary: Boolean = false,
    enabled: Boolean = true,
    height: Dp = 48.dp,
) {
    var focused by remember { mutableStateOf(false) }
    val ring = if (focused) Modifier.border(2.dp, Nsc.Chakra, RoundedCornerShape(14.dp)) else Modifier
    val m = modifier.height(height).onFocusChanged { focused = it.isFocused }.then(ring)
    if (primary) {
        Button(
            onClick = onClick, enabled = enabled, modifier = m, shape = RoundedCornerShape(14.dp),
            colors = ButtonDefaults.buttonColors(containerColor = Nsc.Orange, contentColor = Color.Black),
            contentPadding = PaddingValues(horizontal = 22.dp),
        ) { Text(text, fontWeight = FontWeight.ExtraBold) }
    } else {
        OutlinedButton(
            onClick = onClick, enabled = enabled, modifier = m, shape = RoundedCornerShape(14.dp),
            border = BorderStroke(1.dp, Nsc.Blue.copy(alpha = if (enabled) 0.8f else 0.3f)),
            contentPadding = PaddingValues(horizontal = 18.dp),
        ) { Text(text, color = if (enabled) Nsc.Text else Nsc.TextDim) }
    }
}

enum class Level { OK, WARN, BAD, INFO }

@Composable
fun StatusPill(text: String, level: Level) {
    val c = when (level) { Level.OK -> Nsc.Ok; Level.WARN -> Nsc.Warn; Level.BAD -> Nsc.Bad; Level.INFO -> Nsc.Blue }
    Row(
        Modifier.background(c.copy(alpha = 0.14f), RoundedCornerShape(50)).padding(horizontal = 10.dp, vertical = 4.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Box(Modifier.size(8.dp).background(c, CircleShape))
        Spacer(Modifier.width(6.dp))
        Text(text, style = MaterialTheme.typography.labelMedium, color = c)
    }
}

@Composable
fun KeyValue(k: String, v: String, vColor: Color = Nsc.Text) {
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
        Text(k, color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium, modifier = Modifier.weight(0.42f))
        Text(v, color = vColor, style = MaterialTheme.typography.bodyMedium, modifier = Modifier.weight(0.58f))
    }
}

@Composable
fun Progress(fraction: Float, label: String) {
    Column(Modifier.fillMaxWidth()) {
        Text(label, style = MaterialTheme.typography.bodyMedium, color = Nsc.TextDim)
        Spacer(Modifier.height(6.dp))
        LinearProgressIndicator(
            progress = { fraction }, modifier = Modifier.fillMaxWidth().height(8.dp),
            color = Nsc.Orange, trackColor = Nsc.PanelHi,
        )
    }
}

@Composable
fun ScreenTitle(title: String, subtitle: String? = null) {
    Column {
        Text(title, style = MaterialTheme.typography.headlineMedium, color = Nsc.Text)
        if (subtitle != null) Text(subtitle, style = MaterialTheme.typography.bodyMedium, color = Nsc.TextDim)
    }
}
