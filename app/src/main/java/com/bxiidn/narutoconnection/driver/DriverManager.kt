package com.bxiidn.narutoconnection.driver

import android.app.ActivityManager
import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Build
import android.os.ParcelFileDescriptor
import com.bxiidn.narutoconnection.core.AppLog
import com.bxiidn.narutoconnection.core.FileUtil
import com.bxiidn.narutoconnection.core.Paths
import com.bxiidn.narutoconnection.core.Prefs
import com.bxiidn.narutoconnection.nativebridge.NativeCore
import kotlinx.coroutines.delay
import org.json.JSONArray
import org.json.JSONObject
import java.io.File

data class DriverPackage(
    val id: String,
    val name: String,
    val description: String,
    val author: String,
    val packageVersion: String,
    val vendor: String,
    val driverVersion: String,
    val minApi: Int,
    val libraryName: String,
    val dir: File,
    val validation: JSONObject,
    val lastTest: JSONObject?,
) {
    val valid: Boolean get() = validation.optBoolean("valid")
}

/** Candidate sources documented for the user (not bundled; the user imports the zip). */
object TurnipCandidates {
    data class Candidate(val title: String, val source: String, val note: String)
    val list = listOf(
        Candidate(
            "Mesa Turnip (build AdrenoTools) — rilis stabil terbaru",
            "https://github.com/K11MCH1/AdrenoToolsDrivers/releases",
            "Turnip dari Mesa upstream; dukungan a6xx (termasuk Adreno 650) ada di Mesa sejak lama. Pilih paket berlabel Turnip, bukan 'Qualcomm Driver'. Belum diuji di Pad 6 oleh proyek ini.",
        ),
        Candidate(
            "Mesa Turnip CI build",
            "https://github.com/Weab-chan/freedreno_turnip-CI/releases",
            "Build otomatis dari Mesa main. Lebih baru, risiko regresi lebih tinggi. Belum diuji di Pad 6.",
        ),
        Candidate(
            "Kode sumber Mesa (Turnip/freedreno)",
            "https://gitlab.freedesktop.org/mesa/mesa",
            "Sumber penerbit asli; build sendiri bila ingin versi yang dapat ditelusuri penuh.",
        ),
    )
}

class DriverManager(private val ctx: Context, private val paths: Paths, private val prefs: Prefs) {
    companion object {
        private const val TAG = "Driver"
        const val SYSTEM = "system"
        private val ANDROID_SYSTEM_LIBS = setOf(
            "libc.so", "libm.so", "libdl.so", "liblog.so", "libz.so", "libsync.so", "libnativewindow.so",
            "libandroid.so", "libhardware.so", "libcutils.so", "libutils.so", "libc++.so", "libvndksupport.so",
            "libdmabufheap.so", "libEGL.so", "libGLESv2.so", "libvulkan.so", "libgsl.so", "libllvm-glnext.so",
            "libadreno_utils.so", "libbase.so", "libhidlbase.so", "libdrm.so", "libexpat.so", "libui.so",
        )
        // HMI = Android Vulkan HAL module (hwvulkan): the form libvulkan.so loads as vulkan.<board>.so, which is what
        // libadrenotools redirects. Turnip builds for Android export only HMI; desktop-style ICDs export vk_icd*.
        private val DRIVER_EXPORTS = arrayOf("vk_icdGetInstanceProcAddr", "vkGetInstanceProcAddr", "vk_icdNegotiateLoaderICDInterfaceVersion", "HMI")
    }

    fun list(): List<DriverPackage> =
        paths.drivers.listFiles { f -> f.isDirectory }?.mapNotNull { load(it) }?.sortedBy { it.name } ?: emptyList()

    fun get(id: String): DriverPackage? = list().firstOrNull { it.id == id }

    private fun load(dir: File): DriverPackage? = try {
        val meta = JSONObject(File(dir, "meta.json").readText())
        val validation = File(dir, "validation.json").takeIf { it.isFile }?.let { JSONObject(it.readText()) } ?: JSONObject().put("valid", false)
        val last = File(dir, "last_test.json").takeIf { it.isFile }?.let { JSONObject(it.readText()) }
        DriverPackage(
            dir.name, meta.optString("name", dir.name), meta.optString("description"), meta.optString("author"),
            meta.optString("packageVersion"), meta.optString("vendor"), meta.optString("driverVersion"),
            meta.optInt("minApi", 0), meta.optString("libraryName"), dir, validation, last,
        )
    } catch (t: Throwable) {
        AppLog.w(TAG, "cannot load driver dir ${dir.name}", t)
        null
    }

    /** Imports an AdrenoTools-format zip (meta.json + driver .so). Never touches system drivers. */
    fun import(uri: Uri): Result<DriverPackage> = runCatching {
        val staging = File(paths.tmp, "drv_${System.currentTimeMillis()}").apply { mkdirs() }
        try {
            ctx.contentResolver.openInputStream(uri)?.use { FileUtil.unzip(it, staging, 512L shl 20) }
                ?: error("Tidak dapat membuka paket.")
            val metaFile = staging.walkTopDown().firstOrNull { it.name == "meta.json" }
                ?: error("meta.json tidak ditemukan — bukan paket driver format AdrenoTools.")
            val meta = JSONObject(metaFile.readText())
            val libName = meta.optString("libraryName").ifEmpty { error("meta.json tidak memiliki 'libraryName'.") }
            if (libName.contains('/') || libName.contains("..")) error("libraryName tidak valid.")
            val lib = metaFile.parentFile!!.resolve(libName).takeIf { it.isFile }
                ?: error("File driver '$libName' tidak ada di paket.")
            val idBase = (meta.optString("name", "driver") + "_" + meta.optString("packageVersion", "")).lowercase()
                .replace(Regex("[^a-z0-9._-]+"), "_").trim('_').take(48).ifEmpty { "driver" }
            var id = idBase
            var n = 2
            while (File(paths.drivers, id).exists()) id = "${idBase}_${n++}"
            val dest = File(paths.drivers, id).apply { mkdirs() }
            metaFile.parentFile!!.listFiles()?.forEach { f -> if (f.isFile) f.copyTo(File(dest, f.name), overwrite = true) }
            val validation = validate(dest, meta, libName)
            File(dest, "validation.json").writeText(validation.toString(2))
            AppLog.i(TAG, "imported driver $id valid=${validation.optBoolean("valid")}")
            load(dest) ?: error("Gagal memuat driver yang diimpor.")
        } finally {
            staging.deleteRecursively()
        }
    }

    private fun validate(dir: File, meta: JSONObject, libName: String): JSONObject {
        val v = JSONObject()
        val problems = JSONArray()
        val notes = JSONArray()
        val lib = File(dir, libName)
        v.put("libraryName", libName)
        v.put("sha256", FileUtil.sha256(lib))
        v.put("size", lib.length())
        val minApi = meta.optInt("minApi", 0)
        if (minApi > Build.VERSION.SDK_INT) problems.put("Butuh Android API $minApi, perangkat API ${Build.VERSION.SDK_INT}.")
        if (!Build.SUPPORTED_64_BIT_ABIS.contains("arm64-v8a")) problems.put("Perangkat tidak mendukung arm64-v8a.")
        val elf = ParcelFileDescriptor.open(lib, ParcelFileDescriptor.MODE_READ_ONLY).use { pfd ->
            JSONObject(NativeCore.auditElf(pfd.fd, DRIVER_EXPORTS))
        }
        v.put("elf", elf)
        if (!elf.optBoolean("valid")) problems.put("ELF tidak valid: ${elf.optString("error")}")
        val found = elf.optJSONArray("foundExports")?.let { a -> (0 until a.length()).map { a.getString(it) } } ?: emptyList()
        if (found.none { it == "vk_icdGetInstanceProcAddr" || it == "vkGetInstanceProcAddr" || it == "HMI" })
            problems.put("Tidak mengekspor HMI (modul HAL Vulkan Android) maupun vk_icdGetInstanceProcAddr — bukan driver Vulkan.")
        if ("HMI" in found) notes.put("Modul HAL Vulkan Android (HMI), format yang dimuat libvulkan/adrenotools.")
        val needed = elf.optJSONArray("needed")?.let { a -> (0 until a.length()).map { a.getString(it) } } ?: emptyList()
        val bundled = dir.listFiles()?.map { it.name }?.toSet() ?: emptySet()
        val unknown = needed.filter { it !in ANDROID_SYSTEM_LIBS && it !in bundled }
        if (unknown.isNotEmpty()) notes.put("Dependensi tidak dikenal (mungkin gagal dimuat): ${unknown.joinToString()}")
        val vendor = meta.optString("vendor") + " " + meta.optString("name") + " " + meta.optString("description")
        if (vendor.contains("turnip", true) || vendor.contains("mesa", true)) notes.put("Teridentifikasi sebagai Mesa Turnip dari meta.json.")
        if (vendor.contains("a7xx", true) && !vendor.contains("a6xx", true)) notes.put("Paket menyebut a7xx tanpa a6xx; Adreno 650 adalah a6xx — uji dulu sebelum dipakai.")
        v.put("problems", problems)
        v.put("notes", notes)
        v.put("valid", problems.length() == 0)
        return v
    }

    fun delete(id: String) {
        if (prefs.selectedDriver == id) prefs.selectedDriver = SYSTEM
        File(paths.drivers, id).deleteRecursively()
    }

    fun select(id: String): String? {
        if (id == SYSTEM) { prefs.selectedDriver = SYSTEM; return null }
        val d = get(id) ?: return "Driver tidak ditemukan."
        if (!d.valid) return "Driver gagal validasi; tidak dapat dipilih."
        if (d.lastTest?.optBoolean("ok") != true) return "Uji driver di proses terpisah harus lulus dulu sebelum dipilih."
        prefs.selectedDriver = id
        return null
    }

    /**
     * Runs the probe in the isolated ":gpuprobe" process and waits for its report.
     * A crash in the driver kills only that process; the result is then recorded as failed and,
     * if the crashing driver was selected, the selection falls back to the system driver.
     */
    /** Runs the native renderer self-test on driver [id] with the launcher's renderer settings. */
    /** Intent for the native engine runtime on the selected driver with the launcher's graphics settings. */
    fun runtimeIntent(id: String, mode: Int = prefs.runtimeMode): Intent? {
        val pkg = if (id == SYSTEM) null else get(id)
        if (id != SYSTEM && (pkg == null || !pkg.valid)) return null
        return Intent(ctx, com.bxiidn.narutoconnection.engine.EngineActivity::class.java)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_CUSTOM, id != SYSTEM)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_DRIVER_DIR, pkg?.dir?.absolutePath?.let { "$it/" } ?: "")
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_DRIVER_NAME, pkg?.libraryName ?: "")
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_CACHE, File(paths.shaderCache, "pipeline_$id.bin").absolutePath)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_SCALE, prefs.renderScale)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_FPS, prefs.fpsCap)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_MIPSKIP, prefs.textureMipSkip)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_ASPECT, prefs.aspect16x10)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_THERMAL, true)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_SHADOW, prefs.shadowQuality)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_FXAA, prefs.fxaa)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_BLOOM, prefs.bloom)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_EFFECTS, prefs.effectsQuality)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_SAVE, File(paths.saves, "_engine/runtime_state.txt").absolutePath)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_OVERLAY, File(paths.prepared, "vfs_overlay.json").absolutePath)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_ASSETS, paths.engineAssets.absolutePath)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_MODE, mode)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_PLAYER, prefs.playerArchetype)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_OPPONENT, prefs.opponentArchetype)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_AI, prefs.aiLevel)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_ANISO, prefs.anisotropy)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_SHARPEN, prefs.sharpen)
            .putExtra(com.bxiidn.narutoconnection.engine.EngineActivity.EXTRA_REPORT, File(paths.reports, "runtime_latest.json").absolutePath)
    }

    suspend fun rendererSelfTest(id: String, onState: (String) -> Unit): JSONObject {
        val started = System.currentTimeMillis()
        val out = File(paths.reports, "selftest_${id}_$started.json")
        val pkg = if (id == SYSTEM) null else get(id)
        if (id != SYSTEM && (pkg == null || !pkg.valid)) return JSONObject().put("pass", false).put("error", "Driver tidak valid.")
        val cache = File(paths.shaderCache, "pipeline_$id.bin")
        val intent = Intent(ctx, GpuProbeService::class.java)
            .putExtra(GpuProbeService.EXTRA_MODE, "selftest")
            .putExtra(GpuProbeService.EXTRA_OUT, out.absolutePath)
            .putExtra(GpuProbeService.EXTRA_CUSTOM, id != SYSTEM)
            .putExtra(GpuProbeService.EXTRA_DRIVER_DIR, pkg?.dir?.absolutePath?.let { "$it/" } ?: "")
            .putExtra(GpuProbeService.EXTRA_DRIVER_NAME, pkg?.libraryName ?: "")
            .putExtra(GpuProbeService.EXTRA_CACHE, cache.absolutePath)
            .putExtra(GpuProbeService.EXTRA_SCALE, prefs.renderScale)
            .putExtra(GpuProbeService.EXTRA_FPS, prefs.fpsCap)
            .putExtra(GpuProbeService.EXTRA_MIPSKIP, prefs.textureMipSkip)
        onState("Uji renderer di proses :gpuprobe…")
        ctx.startService(intent)
        val deadline = started + 90_000
        while (System.currentTimeMillis() < deadline) {
            delay(400)
            if (out.isFile && out.length() > 0) {
                runCatching { JSONObject(out.readText()) }.getOrNull()?.let {
                    it.put("driverId", id).put("durationMs", System.currentTimeMillis() - started)
                    File(paths.reports, "selftest_latest.json").writeText(it.toString(2))
                    return it
                }
            }
            if (System.currentTimeMillis() - started > 3000 && !probeProcessAlive() && !out.isFile) { delay(500); if (!out.isFile) break }
        }
        return JSONObject().put("pass", false).put("crashed", true).put("driverId", id)
            .put("error", "Proses uji berhenti tanpa laporan (kemungkinan crash driver). ${exitReason(started)}")
    }

    suspend fun test(id: String, workloadMiB: Int = 32, iterations: Int = 30, onState: (String) -> Unit): JSONObject {
        val started = System.currentTimeMillis()
        val out = File(paths.reports, "gpuprobe_${id}_$started.json")
        val pkg = if (id == SYSTEM) null else get(id)
        if (id != SYSTEM && (pkg == null || !pkg.valid)) {
            return JSONObject().put("ok", false).put("error", "Driver tidak valid; uji dibatalkan.")
        }
        val intent = Intent(ctx, GpuProbeService::class.java)
            .putExtra(GpuProbeService.EXTRA_OUT, out.absolutePath)
            .putExtra(GpuProbeService.EXTRA_CUSTOM, id != SYSTEM)
            .putExtra(GpuProbeService.EXTRA_DRIVER_DIR, pkg?.dir?.absolutePath?.let { "$it/" } ?: "")
            .putExtra(GpuProbeService.EXTRA_DRIVER_NAME, pkg?.libraryName ?: "")
            .putExtra(GpuProbeService.EXTRA_WORKLOAD, workloadMiB)
            .putExtra(GpuProbeService.EXTRA_ITER, iterations)
        onState("Menjalankan uji di proses :gpuprobe…")
        ctx.startService(intent)
        val deadline = started + 90_000
        var result: JSONObject? = null
        while (System.currentTimeMillis() < deadline) {
            delay(400)
            if (out.isFile && out.length() > 0) {
                result = runCatching { JSONObject(out.readText()) }.getOrNull()
                if (result != null) break
            }
            if (System.currentTimeMillis() - started > 3000 && !probeProcessAlive() && !out.isFile) {
                delay(500)
                if (!out.isFile) break
            }
        }
        val res = result ?: JSONObject()
            .put("ok", false)
            .put("crashed", true)
            .put("error", "Proses uji berhenti tanpa laporan (kemungkinan crash driver). ${exitReason(started)}")
        res.put("testedAt", started).put("durationMs", System.currentTimeMillis() - started).put("driverId", id)
        res.put("synthetic", true)
        if (id != SYSTEM) {
            File(paths.drivers, "$id/last_test.json").writeText(res.toString(2))
            if (!res.optBoolean("ok") && prefs.selectedDriver == id) {
                prefs.selectedDriver = SYSTEM
                res.put("fallback", "Driver gagal; pilihan dikembalikan ke driver bawaan Qualcomm.")
                AppLog.w(TAG, "driver $id failed test -> fallback to system")
            }
        } else {
            File(paths.reports, "gpuprobe_system_latest.json").writeText(res.toString(2))
        }
        if (!out.isFile) out.writeText(res.toString(2))
        AppLog.i(TAG, "probe $id ok=${res.optBoolean("ok")}")
        return res
    }

    fun systemLastTest(): JSONObject? = File(paths.reports, "gpuprobe_system_latest.json").takeIf { it.isFile }
        ?.let { runCatching { JSONObject(it.readText()) }.getOrNull() }

    private fun probeProcessAlive(): Boolean {
        val am = ctx.getSystemService(ActivityManager::class.java) ?: return false
        return am.runningAppProcesses?.any { it.processName.endsWith(":gpuprobe") } == true
    }

    private fun exitReason(since: Long): String {
        if (Build.VERSION.SDK_INT < 30) return ""
        val am = ctx.getSystemService(ActivityManager::class.java) ?: return ""
        return try {
            am.getHistoricalProcessExitReasons(ctx.packageName, 0, 10)
                .firstOrNull { it.processName.endsWith(":gpuprobe") && it.timestamp >= since }
                ?.let { "Alasan keluar: ${it.reason} (${it.description ?: "-"}), status ${it.status}." } ?: ""
        } catch (t: Throwable) { "" }
    }
}
