package com.bxiidn.narutoconnection.engine

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.view.MotionEvent
import android.view.View
import com.bxiidn.narutoconnection.nativebridge.EngineRuntime
import kotlin.math.hypot
import kotlin.math.min

/**
 * On-screen controls for the engine runtime: a virtual stick (axes 0/1) and engine action buttons
 * (bits as in engine/runtime: 0 serang, 1 lompat, 2 skill, 3 isi energi, 4 tahan, 5 dash, 6 spesial, 7 mode).
 * Pointers that start outside every control are forwarded as plain touches (camera drag / pinch).
 */
class PadView(ctx: Context) : View(ctx) {
    private data class Btn(val bit: Int, val label: String, val fx: Float, val fy: Float, val r: Float, val fightOnly: Boolean = true)
    private val buttons = listOf(
        Btn(0, "Serang", 0.90f, 0.80f, 0.075f), Btn(1, "Lompat", 0.80f, 0.90f, 0.055f),
        Btn(2, "Skill", 0.80f, 0.68f, 0.055f), Btn(5, "Dash", 0.92f, 0.60f, 0.050f),
        Btn(4, "Tahan", 0.69f, 0.88f, 0.050f), Btn(3, "Isi", 0.69f, 0.70f, 0.045f),
        Btn(6, "Spesial", 0.92f, 0.42f, 0.050f), Btn(7, "Mode", 0.95f, 0.08f, 0.040f, fightOnly = false),
    )
    var fightMode = true
        set(v) { if (field != v) { field = v; invalidate() } }
    private val owner = HashMap<Int, Any>()           // pointer id -> "stick" | Btn | "free"
    private var stickId = -1
    private var stickCx = 0f; private var stickCy = 0f; private var knobX = 0f; private var knobY = 0f
    private val down = HashSet<Int>()
    private val fill = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = 0x55FFFFFF }
    private val fillOn = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = 0xAAFFB040.toInt() }
    private val ring = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = 0x88FFFFFF.toInt(); style = Paint.Style.STROKE; strokeWidth = 4f }
    private val text = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.WHITE; textAlign = Paint.Align.CENTER }

    private fun unit() = min(width, height).toFloat()
    private fun stickRadius() = unit() * 0.13f
    private fun visible(b: Btn) = fightMode || !b.fightOnly
    private fun hit(x: Float, y: Float): Btn? = buttons.firstOrNull { b ->
        visible(b) && hypot(x - b.fx * width, y - b.fy * height) <= b.r * unit() * 1.15f
    }

    override fun onDraw(c: Canvas) {
        val u = unit()
        text.textSize = u * 0.03f
        if (stickId >= 0) {
            c.drawCircle(stickCx, stickCy, stickRadius(), ring)
            c.drawCircle(knobX, knobY, stickRadius() * 0.45f, fill)
        } else c.drawCircle(width * 0.15f, height * 0.75f, stickRadius(), ring)
        for (b in buttons) if (visible(b)) {
            val x = b.fx * width; val y = b.fy * height
            c.drawCircle(x, y, b.r * u, if (b.bit in down) fillOn else fill)
            c.drawText(b.label, x, y + text.textSize * 0.35f, text)
        }
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        val idx = e.actionIndex
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> {
                val id = e.getPointerId(idx); val x = e.getX(idx); val y = e.getY(idx)
                val b = hit(x, y)
                when {
                    b != null -> { owner[id] = b; press(b.bit, true) }
                    stickId < 0 && x < width * 0.4f && y > height * 0.35f -> {
                        owner[id] = "stick"; stickId = id; stickCx = x; stickCy = y; knobX = x; knobY = y
                    }
                    else -> owner[id] = "free"
                }
            }
            MotionEvent.ACTION_MOVE -> for (p in 0 until e.pointerCount) {
                if (e.getPointerId(p) == stickId) {
                    val r = stickRadius()
                    var dx = e.getX(p) - stickCx; var dy = e.getY(p) - stickCy
                    val l = hypot(dx, dy); if (l > r) { dx *= r / l; dy *= r / l }
                    knobX = stickCx + dx; knobY = stickCy + dy
                    EngineRuntime.nativeAxis(0, dx / r); EngineRuntime.nativeAxis(1, dy / r)
                }
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP, MotionEvent.ACTION_CANCEL -> {
                val ids = if (e.actionMasked == MotionEvent.ACTION_CANCEL) (0 until e.pointerCount).map { e.getPointerId(it) } else listOf(e.getPointerId(idx))
                for (id in ids) {
                    when (val o = owner.remove(id)) {
                        is Btn -> press(o.bit, false)
                        "stick" -> { stickId = -1; EngineRuntime.nativeAxis(0, 0f); EngineRuntime.nativeAxis(1, 0f) }
                    }
                }
            }
        }
        forwardFree(e)
        invalidate()
        return true
    }

    private fun press(bit: Int, on: Boolean) {
        if (on) down.add(bit) else down.remove(bit)
        EngineRuntime.nativeButton(bit, on)
    }

    /** Sends the pointers owned by no control as the engine touch list (camera drag/pinch). */
    private fun forwardFree(e: MotionEvent) {
        val ending = e.actionMasked == MotionEvent.ACTION_UP || e.actionMasked == MotionEvent.ACTION_CANCEL
        val ids = ArrayList<Int>(); val xy = ArrayList<Float>()
        if (!ending) for (p in 0 until e.pointerCount) {
            if (e.actionMasked == MotionEvent.ACTION_POINTER_UP && p == e.actionIndex) continue
            val id = e.getPointerId(p)
            if (owner[id] == "free") { ids.add(id); xy.add(e.getX(p)); xy.add(e.getY(p)) }
        }
        EngineRuntime.nativeTouches(ids.toIntArray(), xy.toFloatArray(), ids.size)
    }
}
