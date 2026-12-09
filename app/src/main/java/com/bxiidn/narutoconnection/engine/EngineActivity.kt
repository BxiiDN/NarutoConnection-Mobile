package com.bxiidn.narutoconnection.engine

import android.app.Activity
import android.graphics.Color
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.Gravity
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.SurfaceHolder
import android.view.SurfaceView
import android.view.WindowManager
import android.widget.FrameLayout
import android.widget.TextView
import com.bxiidn.narutoconnection.nativebridge.EngineRuntime
import org.json.JSONObject
import java.io.File

/**
 * Native engine runtime on a SurfaceView, in the isolated ":engine" process. The scene is procedural
 * engine test content (no game assets): it exercises the Vulkan renderer, skinning, camera, collision,
 * input, AAudio, diagnostics and the thermal governor on the device.
 */
class EngineActivity : Activity(), SurfaceHolder.Callback {
    companion object {
        const val EXTRA_CUSTOM = "custom"; const val EXTRA_DRIVER_DIR = "driverDir"; const val EXTRA_DRIVER_NAME = "driverName"
        const val EXTRA_CACHE = "cache"; const val EXTRA_SCALE = "scale"; const val EXTRA_FPS = "fps"
        const val EXTRA_MIPSKIP = "mipSkip"; const val EXTRA_ASPECT = "aspect"; const val EXTRA_THERMAL = "thermal"
        const val EXTRA_REPORT = "report"
    }
    private lateinit var overlay: TextView
    private val ui = Handler(Looper.getMainLooper())
    private var started = false
    private var startError = ""
    private var report: File? = null
    private var maxSeen = JSONObject()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        val surface = SurfaceView(this)
        surface.holder.addCallback(this)
        overlay = TextView(this).apply {
            setTextColor(Color.WHITE); setBackgroundColor(0x88000000.toInt()); textSize = 12f; setPadding(16, 10, 16, 10)
            typeface = android.graphics.Typeface.MONOSPACE
        }
        val root = FrameLayout(this)
        root.addView(surface, FrameLayout.LayoutParams(-1, -1))
        root.addView(overlay, FrameLayout.LayoutParams(-2, -2, Gravity.TOP or Gravity.START))
        setContentView(root)
        surface.setOnTouchListener { _, e -> touches(e); true }
        report = intent.getStringExtra(EXTRA_REPORT)?.let { File(it) }
        val i = intent
        val tmp = File(cacheDir, "engine_tmp").apply { mkdirs() }.absolutePath + "/"
        startError = EngineRuntime.nativeStart(
            i.getBooleanExtra(EXTRA_CUSTOM, false), applicationInfo.nativeLibraryDir,
            i.getStringExtra(EXTRA_DRIVER_DIR) ?: "", i.getStringExtra(EXTRA_DRIVER_NAME) ?: "", tmp,
            i.getStringExtra(EXTRA_CACHE) ?: File(cacheDir, "pipeline_engine.bin").absolutePath,
            i.getFloatExtra(EXTRA_SCALE, 0.75f), i.getIntExtra(EXTRA_FPS, 60), i.getIntExtra(EXTRA_MIPSKIP, 0),
            i.getBooleanExtra(EXTRA_ASPECT, true), i.getBooleanExtra(EXTRA_THERMAL, true),
        )
        started = startError.isEmpty()
        ui.post(tick)
    }

    private val tick = object : Runnable {
        override fun run() {
            val j = if (started) runCatching { JSONObject(EngineRuntime.nativeDiagnostics()) }.getOrDefault(JSONObject()) else JSONObject()
            overlay.text = if (!started) "Runtime gagal: $startError" else format(j)
            if (started && j.has("fps")) {
                // Keep worst values for the report written on exit.
                for (k in listOf("frameMsMax", "cpuC", "gpuC", "skinC", "rssMiB", "thermalLevel")) {
                    if (j.optDouble(k, -1.0) > maxSeen.optDouble(k, -1.0)) maxSeen.put(k, j.optDouble(k))
                }
                maxSeen.put("last", j)
            }
            ui.postDelayed(this, 500)
        }
    }

    private fun format(j: JSONObject): String = buildString {
        append("FPS %.1f (cap %d)  frame avg %.1f / p99 %.1f / max %.1f ms\n".format(
            j.optDouble("fps"), j.optInt("fpsCap"), j.optDouble("frameMsAvg"), j.optDouble("frameMsP99"), j.optDouble("frameMsMax")))
        append("internal %dx%d  skala %.2f  termal L%d (%s)  status API %d  headroom %.2f\n".format(j.optInt("internalW"), j.optInt("internalH"),
            j.optDouble("renderScale"), j.optInt("thermalLevel"), j.optString("thermalReason"), j.optInt("thermalStatus", -1), j.optDouble("headroom", -1.0)))
        append("CPU %.0f%%  RSS %.0f MiB  RAM bebas %.0f/%.0f MiB\n".format(j.optDouble("cpuPercent"), j.optDouble("rssMiB"), j.optDouble("memAvailMiB"), j.optDouble("memTotalMiB")))
        fun t(k: String) = j.optDouble(k, -1.0).let { if (it < 0) "-" else "%.1f°C".format(it) }
        append("suhu CPU ${t("cpuC")}  GPU ${t("gpuC")}  skin ${t("skinC")}  baterai ${t("batteryC")}\n")
        append("GPU busy ${j.optInt("gpuBusy", -1).let { if (it < 0) "-" else "$it%" }}  ${j.optLong("gpuMHz", -1).let { if (it < 0) "" else "$it MHz" }}\n")
        append("audio ${if (j.optBoolean("audio")) "AAudio aktif" else "tidak aktif"}  worker ${j.optInt("workers")}  cache ${j.optInt("cacheBudgetMiB")} MiB\n")
        append(j.optString("status"))
    }

    private fun touches(e: MotionEvent) {
        val n = if (e.actionMasked == MotionEvent.ACTION_UP || e.actionMasked == MotionEvent.ACTION_CANCEL) 0 else e.pointerCount
        val ids = IntArray(n); val xy = FloatArray(n * 2)
        var k = 0
        for (p in 0 until e.pointerCount) {
            if (k >= n) break
            if (e.actionMasked == MotionEvent.ACTION_POINTER_UP && p == e.actionIndex) continue
            ids[k] = e.getPointerId(p); xy[2 * k] = e.getX(p); xy[2 * k + 1] = e.getY(p); k++
        }
        EngineRuntime.nativeTouches(ids, xy, k)
        if (e.actionMasked == MotionEvent.ACTION_DOWN && e.x < 200 && e.y > (window.decorView.height - 200)) EngineRuntime.nativeTone(660f)
    }

    override fun onGenericMotionEvent(e: MotionEvent): Boolean {
        if (e.source and InputDevice.SOURCE_JOYSTICK != InputDevice.SOURCE_JOYSTICK || e.action != MotionEvent.ACTION_MOVE) return super.onGenericMotionEvent(e)
        val axes = intArrayOf(MotionEvent.AXIS_X, MotionEvent.AXIS_Y, MotionEvent.AXIS_Z, MotionEvent.AXIS_RZ,
            MotionEvent.AXIS_LTRIGGER, MotionEvent.AXIS_RTRIGGER, MotionEvent.AXIS_HAT_X, MotionEvent.AXIS_HAT_Y)
        axes.forEachIndexed { i, a ->
            val v = e.getAxisValue(a)
            EngineRuntime.nativeAxis(i, if (i < 4 && kotlin.math.abs(v) < 0.15f) 0f else v)
        }
        return true
    }

    override fun onKeyDown(code: Int, e: KeyEvent): Boolean = key(code, true) || super.onKeyDown(code, e)
    override fun onKeyUp(code: Int, e: KeyEvent): Boolean = key(code, false) || super.onKeyUp(code, e)
    private fun key(code: Int, down: Boolean): Boolean {
        val bit = when (code) {
            KeyEvent.KEYCODE_BUTTON_A -> 0; KeyEvent.KEYCODE_BUTTON_B -> 1; KeyEvent.KEYCODE_BUTTON_X -> 2
            KeyEvent.KEYCODE_BUTTON_Y -> 3; KeyEvent.KEYCODE_BUTTON_L1 -> 4; KeyEvent.KEYCODE_BUTTON_R1 -> 5
            KeyEvent.KEYCODE_BUTTON_START -> 6; KeyEvent.KEYCODE_BUTTON_SELECT -> 7; else -> -1
        }
        if (bit < 0) return false
        EngineRuntime.nativeButton(bit, down)
        if (down && bit == 0) EngineRuntime.nativeTone(440f)
        return true
    }

    override fun surfaceCreated(h: SurfaceHolder) {}
    override fun surfaceChanged(h: SurfaceHolder, format: Int, w: Int, hgt: Int) { if (started) EngineRuntime.nativeSurface(h.surface, w, hgt) }
    override fun surfaceDestroyed(h: SurfaceHolder) { if (started) EngineRuntime.nativeSurface(null, 0, 0) }
    override fun onPause() { super.onPause(); if (started) EngineRuntime.nativePause(true) }
    override fun onResume() { super.onResume(); if (started) EngineRuntime.nativePause(false) }

    override fun onDestroy() {
        ui.removeCallbacks(tick)
        if (started) {
            report?.let { f -> runCatching { f.parentFile?.mkdirs(); f.writeText(maxSeen.put("startError", startError).toString(2)) } }
            EngineRuntime.nativeStop()
        } else report?.let { f -> runCatching { f.writeText(JSONObject().put("startError", startError).toString(2)) } }
        super.onDestroy()
        // Native state (driver, threads) is process-wide: end the isolated process with the activity.
        android.os.Process.killProcess(android.os.Process.myPid())
    }
}
