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
import android.net.Uri
import android.os.ParcelFileDescriptor
import android.widget.Button
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.TextView
import com.bxiidn.narutoconnection.core.Paths
import com.bxiidn.narutoconnection.core.Prefs
import com.bxiidn.narutoconnection.nativebridge.EngineRuntime
import com.bxiidn.narutoconnection.scan.GameScanner
import kotlinx.coroutines.runBlocking
import org.json.JSONObject
import java.io.File

/**
 * Native engine runtime on a SurfaceView, in the isolated ":engine" process. Explore and duel modes use
 * procedural engine content plus the user's own OBJ/TGA/WAV files (no game assets). The overlay shows a
 * component checklist (interactive test) and diagnostics; the report is written on exit.
 */
class EngineActivity : Activity(), SurfaceHolder.Callback {
    companion object {
        const val EXTRA_CUSTOM = "custom"; const val EXTRA_DRIVER_DIR = "driverDir"; const val EXTRA_DRIVER_NAME = "driverName"
        const val EXTRA_CACHE = "cache"; const val EXTRA_SCALE = "scale"; const val EXTRA_FPS = "fps"
        const val EXTRA_MIPSKIP = "mipSkip"; const val EXTRA_ASPECT = "aspect"; const val EXTRA_THERMAL = "thermal"
        const val EXTRA_REPORT = "report"; const val EXTRA_SHADOW = "shadow"; const val EXTRA_FXAA = "fxaa"
        const val EXTRA_BLOOM = "bloom"; const val EXTRA_EFFECTS = "effects"; const val EXTRA_SAVE = "save"
        const val EXTRA_OVERLAY = "overlay"; const val EXTRA_ASSETS = "assets"; const val EXTRA_MODE = "mode"
        const val EXTRA_PLAYER = "player"; const val EXTRA_OPPONENT = "opponent"; const val EXTRA_AI = "ai"
        const val EXTRA_ANISO = "aniso"; const val EXTRA_SHARPEN = "sharpen"
    }
    private lateinit var overlay: TextView
    private lateinit var pad: PadView
    private val ui = Handler(Looper.getMainLooper())
    private var started = false
    private var startError = ""
    private var report: File? = null
    private var maxSeen = JSONObject()
    private var compact = true
    private var viewer = false
    private var viewCat = 0
    @Volatile private var mountInfo = ""
    private var mountThread: Thread? = null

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
        pad = PadView(this)
        root.addView(pad, FrameLayout.LayoutParams(-1, -1))
        root.addView(overlay, FrameLayout.LayoutParams(-2, -2, Gravity.TOP or Gravity.START))
        overlay.setOnClickListener { compact = !compact }
        viewer = intent.getIntExtra(EXTRA_MODE, 1) == 2
        if (viewer) {
            // Viewer controls: category and previous/next file. Camera: drag = orbit, pinch = zoom, stick = orbit.
            val bar = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL; setBackgroundColor(0x66000000) }
            fun btn(label: String, onClick: () -> Unit) = Button(this).apply { text = label; isAllCaps = false; setOnClickListener { onClick() } }
            bar.addView(btn("Karakter") { viewCat = 0; EngineRuntime.nativeViewerSelect(0, 0) })
            bar.addView(btn("Arena") { viewCat = 1; EngineRuntime.nativeViewerSelect(1, 0) })
            bar.addView(btn("◀ Sebelumnya") { EngineRuntime.nativeViewerSelect(viewCat, -1) })
            bar.addView(btn("Berikutnya ▶") { EngineRuntime.nativeViewerSelect(viewCat, 1) })
            root.addView(bar, FrameLayout.LayoutParams(-2, -2, Gravity.BOTTOM or Gravity.CENTER_HORIZONTAL))
        }
        setContentView(root)
        report = intent.getStringExtra(EXTRA_REPORT)?.let { File(it) }
        val i = intent
        val tmp = File(cacheDir, "engine_tmp").apply { mkdirs() }.absolutePath + "/"
        startError = EngineRuntime.nativeStart(
            i.getBooleanExtra(EXTRA_CUSTOM, false), applicationInfo.nativeLibraryDir,
            i.getStringExtra(EXTRA_DRIVER_DIR) ?: "", i.getStringExtra(EXTRA_DRIVER_NAME) ?: "", tmp,
            i.getStringExtra(EXTRA_CACHE) ?: File(cacheDir, "pipeline_engine.bin").absolutePath,
            i.getFloatExtra(EXTRA_SCALE, 0.75f), i.getIntExtra(EXTRA_FPS, 60), i.getIntExtra(EXTRA_MIPSKIP, 0),
            i.getBooleanExtra(EXTRA_ASPECT, true), i.getBooleanExtra(EXTRA_THERMAL, true),
            i.getIntExtra(EXTRA_SHADOW, 2), i.getBooleanExtra(EXTRA_FXAA, true), i.getBooleanExtra(EXTRA_BLOOM, true),
            i.getIntExtra(EXTRA_EFFECTS, 1), i.getStringExtra(EXTRA_SAVE) ?: File(filesDir, "runtime_state.txt").absolutePath,
            i.getStringExtra(EXTRA_OVERLAY) ?: "", i.getStringExtra(EXTRA_ASSETS) ?: "",
            i.getIntExtra(EXTRA_MODE, 1), i.getIntExtra(EXTRA_PLAYER, 0), i.getIntExtra(EXTRA_OPPONENT, 1), i.getIntExtra(EXTRA_AI, 1),
            i.getIntExtra(EXTRA_ANISO, 1), i.getFloatExtra(EXTRA_SHARPEN, 0f),
        )
        pad.fightMode = i.getIntExtra(EXTRA_MODE, 1) == 1
        started = startError.isEmpty()
        if (started && viewer) mountGame()
        ui.post(tick)
    }

    private val tick = object : Runnable {
        override fun run() {
            val j = if (started) runCatching { JSONObject(EngineRuntime.nativeDiagnostics()) }.getOrDefault(JSONObject()) else JSONObject()
            overlay.text = if (!started) "Runtime gagal: $startError" else format(j)
            if (j.has("mode")) pad.fightMode = j.optInt("mode") == 1
            if (viewer && j.has("viewCat")) viewCat = j.optInt("viewCat")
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

    private val checkLabels = linkedMapOf(
        "frames" to "frame", "shadows" to "bayangan", "bloom" to "bloom", "fxaa" to "FXAA", "particles" to "partikel",
        "transparency" to "transparan", "animation" to "animasi", "camera" to "kamera", "touch" to "sentuh", "gamepad" to "gamepad",
        "audio" to "audio", "saveLoaded" to "save dimuat", "saveWritten" to "save ditulis", "modOverlay" to "overlay mod",
        "userAssets" to "aset pengguna", "hit" to "hit", "block" to "block", "skill" to "skill", "special" to "spesial", "ko" to "KO",
        "thermalApi" to "API termal",
    )

    /** Lists the game folder (SAF), opens NSUNSC.exe + every .cpk read-only and mounts them in the native viewer. */
    private fun mountGame() {
        val tree = Prefs(this).gameTreeUri?.let(Uri::parse) ?: run { mountInfo = "Folder NSConnection belum dipilih."; return }
        mountInfo = "Mendaftar file game…"
        mountThread = Thread({
            val pfds = ArrayList<ParcelFileDescriptor>()
            try {
                val files = runBlocking { GameScanner(applicationContext, Paths(applicationContext)).listFiles(tree) }
                val exe = files.firstOrNull { it.relPath.substringAfterLast('/').equals("NSUNSC.exe", ignoreCase = true) }
                val cpks = files.filter { it.relPath.endsWith(".cpk", ignoreCase = true) }
                if (exe == null || cpks.isEmpty()) { mountInfo = "NSUNSC.exe atau arsip .cpk tidak ditemukan di folder NSConnection."; return@Thread }
                mountInfo = "Membuka ${cpks.size} arsip CPK…"
                val exePfd = contentResolver.openFileDescriptor(exe.uri, "r") ?: run { mountInfo = "NSUNSC.exe tidak dapat dibuka."; return@Thread }
                pfds += exePfd
                val opened = cpks.mapNotNull { f -> contentResolver.openFileDescriptor(f.uri, "r")?.let { pfds += it; f.relPath to it.fd } }
                val j = JSONObject(EngineRuntime.nativeMountGame(exePfd.fd, opened.map { it.second }.toIntArray(), opened.map { it.first }.toTypedArray()))
                mountInfo = if (!j.optBoolean("keyFound")) "Kunci aset tidak ditemukan di NSUNSC.exe: ${j.optString("keyError")}"
                    else "arsip ${j.optInt("archives")}/${cpks.size}, file ${j.optInt("files")}, karakter ${j.optInt("characters")}, arena ${j.optInt("stages")}" +
                        (j.optJSONArray("failed")?.takeIf { it.length() > 0 }?.let { "\ngagal: ${it.join(", ")}" } ?: "")
            } catch (t: Throwable) {
                mountInfo = "Gagal membuka file game: ${t.javaClass.simpleName}: ${t.message}"
            } finally {
                pfds.forEach { runCatching { it.close() } }   // native side keeps its own dup'ed descriptors
            }
        }, "nsc-mount").also { it.start() }
    }

    private fun formatViewer(j: JSONObject): String = buildString {
        val cat = if (j.optInt("viewCat") == 0) "Karakter" else "Arena"
        val n = j.optInt("viewCount")
        append("PENAMPIL FILE GAME  $cat ${if (n > 0) "${j.optInt("viewIdx") + 1}/$n" else "-"}  (${mountInfo.lineSequence().first()})\n")
        mountInfo.lines().drop(1).forEach { append(it).append('\n') }
        j.optJSONObject("viewer")?.takeIf { it.has("path") }?.let { v ->
            append(v.optString("path")).append('\n')
            if (v.optString("error").isNotEmpty()) append("gagal: ${v.optString("error")}\n")
            else {
                append("model %d (gagal %d)  poligon %d  segitiga %d  tulang %d  bagian kaku %d / skinned %d\n".format(v.optInt("models"),
                    v.optInt("modelsFailed"), v.optInt("polygons"), v.optInt("triangles"), v.optInt("bones"), v.optInt("rigidPlaced"), v.optInt("skinnedParts")))
                append("tekstur %d (GIDX %d, terunggah %d, gagal %d)  material terbaca %d, bagian bertekstur %d/%d  %.0f ms\n".format(
                    v.optInt("textures"), v.optInt("texturesWithGidx"), v.optInt("texturesUploaded"), v.optInt("texturesFailed"),
                    v.optInt("materialsRead"), v.optInt("partsTextured"), v.optInt("polygons"), v.optDouble("ms")))
                if (!compact) {
                    append("hash material ${v.optJSONArray("materialHashes")?.join(" ")}\nhash tekstur ${v.optJSONArray("textureHashes")?.join(" ")}\n")
                    v.optJSONArray("parseErrors")?.takeIf { it.length() > 0 }?.let { append("error urai: ${it.join("; ")}\n") }
                    v.optString("textureError").takeIf { it.isNotEmpty() }?.let { append("error tekstur: $it\n") }
                }
            }
        }
        append("status: ${j.optString("viewStatus")}  FPS %.1f\n".format(j.optDouble("fps")))
        append(j.optString("status"))
        if (compact) append("  (ketuk untuk detail)")
    }

    private fun format(j: JSONObject): String = if (viewer) formatViewer(j) else formatRuntime(j)

    private fun formatRuntime(j: JSONObject): String = buildString {
        j.optJSONObject("fight")?.takeIf { j.optInt("mode") == 1 }?.let { f ->
            val hp = f.optJSONArray("hp"); val en = f.optJSONArray("energy")
            append("DUEL  HP %.0f vs %.0f  energi %.0f vs %.0f  combo %d  waktu %.0f  menang %d / kalah %d  AI %d\n".format(
                hp?.optDouble(0) ?: 0.0, hp?.optDouble(1) ?: 0.0, en?.optDouble(0) ?: 0.0, en?.optDouble(1) ?: 0.0,
                f.optInt("combo"), f.optDouble("time"), f.optInt("wins"), f.optInt("losses"), f.optInt("ai")))
        }
        j.optJSONObject("checks")?.let { c ->
            val ok = checkLabels.filterKeys { c.optBoolean(it) }.values; val todo = checkLabels.filterKeys { !c.optBoolean(it) }.values
            append("cek komponen ${ok.size}/${checkLabels.size}")
            if (todo.isNotEmpty()) append("  belum: ${todo.joinToString(", ")}")
            append("\n")
        }
        append("FPS %.1f  frame p99 %.1f ms  internal %dx%d  termal L%d  bayangan %d  partikel %d\n".format(j.optDouble("fps"),
            j.optDouble("frameMsP99"), j.optInt("internalW"), j.optInt("internalH"), j.optInt("thermalLevel"), j.optInt("shadowMap"), j.optInt("particles")))
        if (compact) { append(j.optString("status")); append("  (ketuk untuk detail)"); return@buildString }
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
        return true
    }

    override fun surfaceCreated(h: SurfaceHolder) {}
    override fun surfaceChanged(h: SurfaceHolder, format: Int, w: Int, hgt: Int) { if (started) EngineRuntime.nativeSurface(h.surface, w, hgt) }
    override fun surfaceDestroyed(h: SurfaceHolder) { if (started) EngineRuntime.nativeSurface(null, 0, 0) }
    override fun onPause() { super.onPause(); if (started) EngineRuntime.nativePause(true) }
    override fun onResume() { super.onResume(); if (started) EngineRuntime.nativePause(false) }

    override fun onDestroy() {
        ui.removeCallbacks(tick)
        mountThread?.join(15_000)
        if (started) {
            report?.let { f -> runCatching { f.parentFile?.mkdirs(); f.writeText(maxSeen.put("startError", startError).toString(2)) } }
            EngineRuntime.nativeStop()
        } else report?.let { f -> runCatching { f.writeText(JSONObject().put("startError", startError).toString(2)) } }
        super.onDestroy()
        // Native state (driver, threads) is process-wide: end the isolated process with the activity.
        android.os.Process.killProcess(android.os.Process.myPid())
    }
}
