package com.bxiidn.narutoconnection.controls

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.rotate
import androidx.compose.ui.input.pointer.PointerId
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.onSizeChanged
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.IntSize
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.bxiidn.narutoconnection.ui.theme.Nsc
import kotlin.math.atan2
import kotlin.math.hypot
import kotlin.math.roundToInt

/** Area at the top reserved for HP/chakra/storm gauges and the timer. */
const val HUD_SAFE_TOP = 0.20f

private data class Touch(val elementId: String, var pos: Offset)

/**
 * Multitouch overlay. In live mode every pointer is bound to the element it first touched,
 * so several buttons (and the stick) can be held at the same time. In edit mode a tap selects
 * an element and dragging moves it.
 */
@Composable
fun TouchOverlay(
    layout: ControlLayout,
    editMode: Boolean,
    selectedId: String?,
    onSelect: (String?) -> Unit,
    onMove: (String, Float, Float) -> Unit,
    onInput: (Set<GameAction>, Float, Float) -> Unit,
    modifier: Modifier = Modifier,
    /** Preview width / real screen width, so a smaller preview shows buttons in true proportion. */
    sizeScale: Float = 1f,
) {
    var size by remember { mutableStateOf(IntSize.Zero) }
    val density = LocalDensity.current
    val k by rememberUpdatedState(sizeScale)
    val touches = remember { mutableStateMapOf<PointerId, Touch>() }
    val currentLayout by rememberUpdatedState(layout)
    val currentEdit by rememberUpdatedState(editMode)
    val onSelectU by rememberUpdatedState(onSelect)
    val onMoveU by rememberUpdatedState(onMove)
    val onInputU by rememberUpdatedState(onInput)
    val pressedIds = touches.values.map { it.elementId }.toSet()
    var stickKnob by remember { mutableStateOf(Offset.Zero) }

    fun centerPx(e: ControlElement) = Offset(e.x * size.width, e.y * size.height)
    fun radiusPx(e: ControlElement) = with(density) { (e.sizeDp * k / 2f).dp.toPx() }

    fun hit(p: Offset): ControlElement? = currentLayout.elements.filter { it.visible }.map { e ->
        e to hypot(p.x - centerPx(e).x, p.y - centerPx(e).y) / (radiusPx(e) * e.hitboxScale)
    }.filter { it.second <= 1f }.minByOrNull { it.second }?.first

    fun publish() {
        val actions = HashSet<GameAction>()
        var mx = 0f
        var my = 0f
        stickKnob = Offset.Zero
        for (t in touches.values) {
            val e = currentLayout.elements.firstOrNull { it.id == t.elementId } ?: continue
            when (e.kind) {
                ElementKind.BUTTON -> GameAction.byName(e.mapping)?.let { actions += it }
                ElementKind.COMBO -> Combos.byId(e.mapping)?.actions?.let { actions += it }
                ElementKind.DPAD -> {
                    val c = centerPx(e)
                    val dx = t.pos.x - c.x
                    val dy = t.pos.y - c.y
                    if (hypot(dx, dy) > radiusPx(e) * 0.25f) {
                        val ang = Math.toDegrees(atan2(dy, dx).toDouble())
                        actions += when {
                            ang >= -45 && ang < 45 -> GameAction.ITEM_RIGHT
                            ang >= 45 && ang < 135 -> GameAction.ITEM_DOWN
                            ang >= -135 && ang < -45 -> GameAction.ITEM_UP
                            else -> GameAction.ITEM_LEFT
                        }
                    }
                }
                ElementKind.STICK -> {
                    val c = centerPx(e)
                    val r = radiusPx(e)
                    var vx = (t.pos.x - c.x) / r * e.sensitivity
                    var vy = (t.pos.y - c.y) / r * e.sensitivity
                    val m = hypot(vx, vy)
                    if (m > 1f) { vx /= m; vy /= m }
                    val mm = hypot(vx, vy)
                    if (mm < e.deadzone) { vx = 0f; vy = 0f } else {
                        val s = ((mm - e.deadzone) / (1f - e.deadzone)) / mm
                        vx *= s; vy *= s
                    }
                    mx = vx; my = vy
                    stickKnob = Offset(vx, vy)
                }
            }
        }
        onInputU(actions, mx, my)
    }

    Box(
        modifier
            .fillMaxSize()
            .onSizeChanged { size = it }
            .pointerInput(Unit) {
                awaitPointerEventScope {
                    var dragging: String? = null
                    while (true) {
                        val ev = awaitPointerEvent()
                        for (ch in ev.changes) {
                            if (currentEdit) {
                                if (ch.pressed && !ch.previousPressed) {
                                    val h = hit(ch.position)
                                    dragging = h?.id
                                    onSelectU(h?.id)
                                } else if (ch.pressed && dragging != null) {
                                    val nx = (ch.position.x / size.width).coerceIn(0.02f, 0.98f)
                                    val ny = (ch.position.y / size.height).coerceIn(0.02f, 0.98f)
                                    onMoveU(dragging!!, nx, ny)
                                } else if (!ch.pressed) {
                                    dragging = null
                                }
                                ch.consume()
                                continue
                            }
                            when {
                                ch.pressed && !ch.previousPressed -> {
                                    hit(ch.position)?.let { touches[ch.id] = Touch(it.id, ch.position) }
                                }
                                ch.pressed -> touches[ch.id]?.let { it.pos = ch.position; touches[ch.id] = it.copy() }
                                else -> touches.remove(ch.id)
                            }
                            ch.consume()
                        }
                        if (!currentEdit) publish()
                    }
                }
            },
    ) {
        if (editMode) {
            Box(
                Modifier.fillMaxWidth().fillMaxHeight(HUD_SAFE_TOP).background(Nsc.Bad.copy(alpha = 0.10f))
                    .border(1.dp, Nsc.Bad.copy(alpha = 0.5f)),
                contentAlignment = Alignment.Center,
            ) {
                Text("Area HUD game (bar HP, chakra, timer): biarkan kosong", color = Nsc.Bad, fontSize = 13.sp)
            }
        }
        for (e in layout.elements.filter { it.visible }) {
            val d = e.sizeDp * sizeScale
            val c = centerPx(e)
            val px = with(density) { (d / 2f).dp.toPx() }
            val selected = editMode && e.id == selectedId
            val hot = e.mapping == GameAction.ATTACK.name || e.mapping == GameAction.AWAKENING.name || e.kind == ElementKind.COMBO
            val pressed = e.id in pressedIds
            Box(
                Modifier.offset { IntOffset((c.x - px).roundToInt(), (c.y - px).roundToInt()) }.size(d.dp)
                    .drawBehind { drawControl(e, hot, pressed, selected, stickKnob) },
                contentAlignment = Alignment.Center,
            ) {
                Text(
                    e.label, color = Color.White.copy(alpha = (e.opacity + 0.35f).coerceAtMost(1f)), fontWeight = if (hot) FontWeight.Bold else FontWeight.Medium,
                    fontSize = with(density) { labelSize(e, d).dp.toSp() }, lineHeight = with(density) { (labelSize(e, d) * 1.15f).dp.toSp() },
                    softWrap = e.label.length > ONE_LINE, textAlign = TextAlign.Center, maxLines = 2, modifier = Modifier.padding(2.dp),
                )
            }
        }
    }
}

private const val ONE_LINE = 9

/** Largest text size (dp) at which the widest line of the label fits inside a control of [d] dp. */
private fun labelSize(e: ControlElement, d: Float): Float {
    if (e.kind == ElementKind.STICK) return d * 0.085f
    val widest = if (e.label.length > ONE_LINE) e.label.split(' ').maxOf { it.length } else e.label.length
    return minOf(d * 0.205f, d * 0.80f / (widest * 0.56f)).coerceIn(4f, 24f)
}

private val RING = Color(0xFFE0A383)

/** Dark glass button with a double ring; attack, awakening and combos glow orange. */
private fun DrawScope.drawControl(e: ControlElement, hot: Boolean, pressed: Boolean, selected: Boolean, knob: Offset) {
    val r = size.minDimension / 2f
    val a = (e.opacity + 0.2f).coerceAtMost(1f)
    val ring = if (selected) Color.White else if (hot) Nsc.Orange else RING
    val glow = if (hot) Nsc.Red else Nsc.Orange
    val line = Stroke((r * 0.055f).coerceAtLeast(1.5.dp.toPx()))
    drawCircle(Brush.radialGradient(0.80f to glow.copy(alpha = 0.40f * a), 1f to Color.Transparent, center = center, radius = r * 1.22f), r * 1.22f)
    if (e.kind == ElementKind.DPAD) {
        val arm = r * 0.62f
        val cr = CornerRadius(r * 0.14f)
        for (s in listOf(Size(2 * r, arm), Size(arm, 2 * r))) {
            val o = Offset(center.x - s.width / 2, center.y - s.height / 2)
            drawRoundRect(Color(0xFF303236).copy(alpha = e.opacity), o, s, cr)
            drawRoundRect(ring.copy(alpha = a * 0.7f), o, s, cr, style = Stroke(line.width * 0.7f))
        }
        return
    }
    val fill = when { pressed -> Nsc.Orange; hot -> Color(0xFF6B2A14); else -> Color(0xFF303236) }
    drawCircle(fill.copy(alpha = e.opacity), r * 0.95f)
    drawCircle(ring.copy(alpha = a), r * 0.96f, style = line)
    drawCircle(Color.White.copy(alpha = 0.22f * a), r * 0.82f, style = Stroke(line.width * 0.5f))
    if (e.kind == ElementKind.STICK) {
        for (i in 0 until 4) {
            val ang = i * 90f
            rotate(ang) {
                val t = r * 0.075f; val y = center.y - r * 0.68f
                drawPath(Path().apply { moveTo(center.x, y - t); lineTo(center.x + t * 1.2f, y + t * 0.7f); lineTo(center.x - t * 1.2f, y + t * 0.7f); close() }, Color.White.copy(alpha = 0.5f * a))
            }
        }
        val kc = center + Offset(knob.x * r * 0.55f, knob.y * r * 0.55f)
        drawCircle(Color(0xFF3A3A3D).copy(alpha = a), r * 0.40f, kc)
        drawCircle(RING.copy(alpha = a), r * 0.40f, kc, style = line)
    }
}

/** Warnings for the layout editor: HUD overlap and overlapping buttons. */
fun layoutWarnings(l: ControlLayout, widthDp: Float, heightDp: Float): List<String> {
    val w = ArrayList<String>()
    val vis = l.elements.filter { it.visible }
    for (e in vis) {
        val topDp = e.y * heightDp - e.sizeDp / 2
        if (topDp < HUD_SAFE_TOP * heightDp) w += "'${e.label}' masuk area HUD atas."
    }
    for (i in vis.indices) for (j in i + 1 until vis.size) {
        val a = vis[i]; val b = vis[j]
        val dist = hypot((a.x - b.x) * widthDp, (a.y - b.y) * heightDp)
        if (dist < (a.sizeDp + b.sizeDp) / 2 * 0.9f) w += "'${a.label}' dan '${b.label}' bertumpuk."
    }
    return w
}
