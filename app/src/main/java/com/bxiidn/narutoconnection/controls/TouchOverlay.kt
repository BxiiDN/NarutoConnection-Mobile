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
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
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
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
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
) {
    var size by remember { mutableStateOf(IntSize.Zero) }
    val density = LocalDensity.current
    val touches = remember { mutableStateMapOf<PointerId, Touch>() }
    val currentLayout by rememberUpdatedState(layout)
    val currentEdit by rememberUpdatedState(editMode)
    val onSelectU by rememberUpdatedState(onSelect)
    val onMoveU by rememberUpdatedState(onMove)
    val onInputU by rememberUpdatedState(onInput)
    val pressedIds = touches.values.map { it.elementId }.toSet()
    var stickKnob by remember { mutableStateOf(Offset.Zero) }

    fun centerPx(e: ControlElement) = Offset(e.x * size.width, e.y * size.height)
    fun radiusPx(e: ControlElement) = with(density) { (e.sizeDp / 2f).dp.toPx() }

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
                Text("Area HUD (bar HP, chakra, Storm, timer) — jangan ditutup tombol", color = Nsc.Bad, fontSize = 13.sp)
            }
        }
        for (e in layout.elements.filter { it.visible }) {
            val d = e.sizeDp
            val c = centerPx(e)
            val px = with(density) { (d / 2f).dp.toPx() }
            val selected = editMode && e.id == selectedId
            val pressed = e.id in pressedIds
            val base = when (e.kind) {
                ElementKind.STICK -> Nsc.Blue
                ElementKind.COMBO -> Nsc.Chakra
                ElementKind.DPAD -> Nsc.Blue
                ElementKind.BUTTON -> if (e.mapping == GameAction.ATTACK.name) Nsc.Orange else Color.White
            }
            Box(
                Modifier
                    .offset { IntOffset((c.x - px).roundToInt(), (c.y - px).roundToInt()) }
                    .size(d.dp)
                    .background(base.copy(alpha = e.opacity * (if (pressed) 0.75f else 0.28f)), if (e.kind == ElementKind.DPAD) RoundedCornerShape(18.dp) else CircleShape)
                    .border(if (selected) 3.dp else 1.5.dp, if (selected) Nsc.Orange else base.copy(alpha = e.opacity), if (e.kind == ElementKind.DPAD) RoundedCornerShape(18.dp) else CircleShape),
                contentAlignment = Alignment.Center,
            ) {
                if (e.kind == ElementKind.STICK) {
                    val k = stickKnob
                    Box(
                        Modifier.offset { IntOffset((k.x * px * 0.6f).roundToInt(), (k.y * px * 0.6f).roundToInt()) }
                            .size((d * 0.42f).dp)
                            .background(Nsc.Chakra.copy(alpha = e.opacity), CircleShape),
                    )
                }
                Text(
                    e.label, color = Color.White.copy(alpha = (e.opacity + 0.35f).coerceAtMost(1f)), fontWeight = FontWeight.Bold,
                    fontSize = if (d < 56) 10.sp else 13.sp, textAlign = TextAlign.Center, modifier = Modifier.padding(2.dp),
                )
            }
        }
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
