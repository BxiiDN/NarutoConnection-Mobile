package com.bxiidn.narutoconnection.ui.components

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.Icon
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Slider
import androidx.compose.material3.SliderDefaults
import androidx.compose.material3.Surface
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.focus.onFocusChanged
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import com.bxiidn.narutoconnection.ui.theme.Nsc

private val R8 = RoundedCornerShape(8.dp)

@Composable
fun Panel(modifier: Modifier = Modifier, title: String? = null, highlight: Boolean = false, content: @Composable ColumnScope.() -> Unit) {
    Surface(
        modifier = modifier,
        shape = RoundedCornerShape(12.dp),
        color = Nsc.Panel.copy(alpha = 0.88f),
        border = BorderStroke(1.dp, if (highlight) Nsc.Orange.copy(alpha = 0.45f) else Nsc.Line),
    ) {
        Column(Modifier.padding(horizontal = 20.dp, vertical = 16.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            if (title != null) Text(title, style = MaterialTheme.typography.titleMedium, color = Nsc.Text)
            content()
        }
    }
}

/** Soft glow behind the primary buttons: stacked translucent rounded rects, no blur needed. */
private fun Modifier.fireGlow(on: Boolean, radius: Dp = 10.dp) = if (!on) this else drawBehind {
    for (i in 1..5) {
        val g = i * 3.dp.toPx()
        drawRoundRect(Nsc.Orange.copy(alpha = 0.10f - i * 0.015f), Offset(-g, -g), Size(size.width + 2 * g, size.height + 2 * g), CornerRadius(radius.toPx() + g))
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
    height: Dp = 44.dp,
    icon: ImageVector? = null,
    danger: Boolean = false,
    tint: Boolean = false,
) {
    var focused by remember { mutableStateOf(false) }
    val edge = when {
        focused -> Nsc.Chakra
        primary -> Nsc.Orange
        danger -> Nsc.Bad.copy(alpha = 0.8f)
        tint -> Nsc.Orange.copy(alpha = 0.55f)
        else -> Color.White.copy(alpha = 0.20f)
    }
    val fill: Brush = when {
        primary -> Nsc.Fire
        danger -> SolidColor(Nsc.Bad.copy(alpha = 0.14f))
        tint -> SolidColor(Nsc.Orange.copy(alpha = 0.20f))
        else -> SolidColor(Nsc.PanelHi.copy(alpha = 0.85f))
    }
    val col = when { danger -> Nsc.Bad; else -> Nsc.Text }.let { if (enabled) it else it.copy(alpha = 0.4f) }
    Row(
        modifier.height(height).fireGlow(primary && enabled).clip(R8)
            .background(fill, R8, alpha = if (enabled) 1f else 0.35f)
            .border(if (focused) 2.dp else 1.dp, if (enabled) edge else edge.copy(alpha = 0.25f), R8)
            .onFocusChanged { focused = it.isFocused }
            .clickable(enabled = enabled, role = Role.Button, onClick = onClick)
            .padding(horizontal = if (height > 50.dp) 26.dp else 16.dp),
        verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.Center,
    ) {
        if (icon != null) { Icon(icon, null, Modifier.size(if (height > 50.dp) 20.dp else 17.dp), tint = col); Spacer(Modifier.width(9.dp)) }
        Text(text, color = col, fontWeight = if (primary) FontWeight.Bold else FontWeight.Medium, maxLines = 1, overflow = TextOverflow.Ellipsis,
            style = if (height > 50.dp) MaterialTheme.typography.titleMedium else MaterialTheme.typography.labelLarge)
    }
}

enum class Level { OK, WARN, BAD, INFO }

@Composable
fun StatusPill(text: String, level: Level) {
    val c = when (level) { Level.OK -> Nsc.Ok; Level.WARN -> Nsc.Warn; Level.BAD -> Nsc.Bad; Level.INFO -> Nsc.Blue }
    Row(
        Modifier.background(c.copy(alpha = 0.14f), RoundedCornerShape(50)).border(1.dp, c.copy(alpha = 0.35f), RoundedCornerShape(50))
            .padding(horizontal = 12.dp, vertical = 4.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Box(Modifier.size(8.dp).background(c, CircleShape))
        Spacer(Modifier.width(7.dp))
        Text(text, style = MaterialTheme.typography.labelMedium, color = c, maxLines = 1)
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

/** Gradient usage bar (fraction 0..1). */
@Composable
fun UsageBar(fraction: Float, modifier: Modifier = Modifier) {
    Box(modifier.fillMaxWidth().height(12.dp).clip(RoundedCornerShape(6.dp)).background(Color.White.copy(alpha = 0.13f))) {
        Box(Modifier.fillMaxHeight().fillMaxWidth(fraction.coerceIn(0f, 1f)).background(Brush.horizontalGradient(listOf(Nsc.Red, Nsc.Orange)), RoundedCornerShape(6.dp)))
    }
}

/** Screen heading with the short orange underline. */
@Composable
fun ScreenTitle(title: String, subtitle: String? = null) {
    Column {
        Text(title, style = MaterialTheme.typography.headlineMedium, color = Nsc.Text)
        Spacer(Modifier.height(8.dp))
        Box(Modifier.width(52.dp).height(3.dp).background(Nsc.Orange, RoundedCornerShape(2.dp)))
        if (subtitle != null) { Spacer(Modifier.height(8.dp)); Text(subtitle, style = MaterialTheme.typography.bodyMedium, color = Nsc.TextDim) }
    }
}

@Composable
fun SectionLabel(text: String) {
    Column(Modifier.fillMaxWidth()) {
        Text(text, style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.Bold, color = Nsc.Text,
            modifier = Modifier.drawBehind { drawRect(Nsc.Orange, Offset(0f, size.height - 2.dp.toPx()), Size(size.width, 2.dp.toPx())) }.padding(bottom = 10.dp))
        HLine()
    }
}

@Composable
fun HLine(color: Color = Nsc.Line) = Box(Modifier.fillMaxWidth().height(1.dp).background(color))

/** A row of equal segments, one selected. */
@Composable
fun Segments(items: List<String>, selected: String, onSelect: (String) -> Unit, modifier: Modifier = Modifier) {
    Row(
        modifier.fillMaxWidth().background(Nsc.Panel.copy(alpha = 0.9f), RoundedCornerShape(12.dp)).border(1.dp, Nsc.Line, RoundedCornerShape(12.dp)).padding(10.dp),
        horizontalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        items.forEach { it0 ->
            val on = it0 == selected
            var focused by remember { mutableStateOf(false) }
            Box(
                Modifier.weight(1f).height(40.dp).fireGlow(on, 8.dp).clip(R8)
                    .background(if (on) Color(0xFF54301F) else Nsc.PanelHi.copy(alpha = 0.6f), R8)
                    .border(if (on || focused) 2.dp else 1.dp, if (focused) Nsc.Chakra else if (on) Nsc.Orange else Nsc.Line, R8)
                    .onFocusChanged { focused = it.isFocused }
                    .selectable(on, role = Role.Tab) { onSelect(it0) },
                contentAlignment = Alignment.Center,
            ) { Text(it0, color = if (on) Nsc.Text else Nsc.TextDim, style = MaterialTheme.typography.labelLarge, maxLines = 1) }
        }
    }
}

/** One entry of a [SelectBox]; [lock] explains why an entry cannot be chosen yet. */
data class Choice<T>(val value: T, val label: String, val lock: String? = null)

@Composable
fun <T> SelectBox(choices: List<Choice<T>>, selected: T, onSelect: (T) -> Unit, modifier: Modifier = Modifier) {
    var open by remember { mutableStateOf(false) }
    var focused by remember { mutableStateOf(false) }
    Box(modifier) {
        Row(
            Modifier.fillMaxWidth().height(42.dp).clip(R8).background(Color(0xFF1C1F26), R8)
                .border(if (focused) 2.dp else 1.dp, if (focused) Nsc.Chakra else Nsc.Line, R8).onFocusChanged { focused = it.isFocused }
                .clickable(role = Role.DropdownList) { open = true }.padding(horizontal = 14.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Text(choices.firstOrNull { it.value == selected }?.label ?: selected.toString(), Modifier.weight(1f), color = Nsc.Text,
                style = MaterialTheme.typography.labelLarge, maxLines = 1, overflow = TextOverflow.Ellipsis)
            Icon(NscIcons.Down, null, Modifier.size(18.dp), tint = Nsc.TextDim)
        }
        DropdownMenu(open, { open = false }, containerColor = Nsc.PanelHi) {
            choices.forEach { c ->
                DropdownMenuItem(
                    text = { Text(c.label + (c.lock?.let { " — $it" } ?: ""), color = if (c.value == selected) Nsc.Orange else if (c.lock == null) Nsc.Text else Nsc.TextDim) },
                    enabled = c.lock == null, onClick = { open = false; onSelect(c.value) },
                )
            }
        }
    }
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun FireSlider(value: Float, range: ClosedFloatingPointRange<Float>, onChange: (Float) -> Unit, modifier: Modifier = Modifier, steps: Int = 0, enabled: Boolean = true) {
    val colors = SliderDefaults.colors(thumbColor = Nsc.Orange, activeTrackColor = Nsc.Orange, inactiveTrackColor = Color(0xFF30323A))
    Slider(
        value = value, onValueChange = onChange, modifier = modifier.height(30.dp), enabled = enabled, colors = colors, steps = steps, valueRange = range,
        thumb = { Box(Modifier.size(20.dp).background(Nsc.Orange.copy(alpha = if (enabled) 1f else 0.4f), CircleShape)) },
        track = {
            val f = ((value - range.start) / (range.endInclusive - range.start)).coerceIn(0f, 1f)
            Box(Modifier.fillMaxWidth().height(6.dp).background(Color(0xFF30323A), CircleShape)) {
                Box(Modifier.fillMaxHeight().fillMaxWidth(f).background(Brush.horizontalGradient(listOf(Nsc.OrangeDeep, Nsc.Orange)), CircleShape))
            }
        },
    )
}

@Composable
fun SliderRow(label: String, valueText: String, value: Float, range: ClosedFloatingPointRange<Float>, steps: Int = 0, onChange: (Float) -> Unit) {
    Column {
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
            Text(label, color = Nsc.TextDim, style = MaterialTheme.typography.labelLarge)
            Text(valueText, color = Nsc.Text, style = MaterialTheme.typography.labelLarge)
        }
        FireSlider(value, range, onChange, steps = steps)
    }
}

@Composable
fun ToggleRow(label: String, on: Boolean, modifier: Modifier = Modifier, locked: Boolean = false, onChange: (Boolean) -> Unit) {
    Row(modifier.height(36.dp), verticalAlignment = Alignment.CenterVertically) {
        Text(label, Modifier.weight(1f), color = if (locked) Nsc.TextDim.copy(alpha = 0.55f) else Nsc.TextDim, style = MaterialTheme.typography.labelLarge, maxLines = 1)
        if (locked) { Icon(NscIcons.Lock, "belum tersedia", Modifier.size(15.dp), tint = Nsc.TextDim.copy(alpha = 0.6f)); Spacer(Modifier.width(8.dp)) }
        Switch(
            on && !locked, onChange, enabled = !locked,
            colors = SwitchDefaults.colors(checkedTrackColor = Nsc.Orange, checkedThumbColor = Color.White, uncheckedTrackColor = Color(0xFF30323A),
                uncheckedThumbColor = Nsc.TextDim, uncheckedBorderColor = Color(0xFF4A4C55)),
        )
    }
}

/** Footer of a screen: status text on the left, actions on the right. */
@Composable
fun BottomBar(left: @Composable RowScope.() -> Unit, right: @Composable RowScope.() -> Unit) {
    Column {
        HLine()
        Row(
            Modifier.fillMaxWidth().background(Nsc.Bar.copy(alpha = 0.92f)).padding(horizontal = 32.dp, vertical = 10.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Row(Modifier.weight(1f), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(18.dp), content = left)
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(14.dp), content = right)
        }
    }
}

/** Standard Reset / Apply footer. [dirty] = there are changes that Apply would write. */
@Composable
fun ApplyBar(dirty: Boolean, onReset: () -> Unit, onApply: () -> Unit, left: (@Composable RowScope.() -> Unit)? = null) = BottomBar(
    left = left ?: {
        if (!dirty) Icon(NscIcons.Check, null, Modifier.size(18.dp), tint = Nsc.TextDim)
        Text(if (dirty) "Unapplied changes" else "Settings saved locally", color = if (dirty) Nsc.Chakra else Nsc.TextDim, style = MaterialTheme.typography.labelLarge)
    },
    right = {
        NscButton("Reset", onReset, height = 42.dp)
        NscButton("Apply", onApply, height = 42.dp, primary = true, enabled = dirty)
    },
)

/** Screen frame: scrolling or fixed body with the footer pinned below it. */
@Composable
fun ScreenFrame(footer: @Composable () -> Unit, body: @Composable ColumnScope.() -> Unit) {
    Column(Modifier.fillMaxWidth().fillMaxHeight()) {
        Column(Modifier.weight(1f).fillMaxWidth().padding(start = 48.dp, end = 48.dp, top = 30.dp), content = body)
        footer()
    }
}
