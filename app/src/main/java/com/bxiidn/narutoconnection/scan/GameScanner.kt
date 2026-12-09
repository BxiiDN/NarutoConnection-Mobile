package com.bxiidn.narutoconnection.scan

import android.content.Context
import android.net.Uri
import android.provider.DocumentsContract
import com.bxiidn.narutoconnection.core.AppLog
import com.bxiidn.narutoconnection.core.FileUtil
import com.bxiidn.narutoconnection.core.Paths
import com.bxiidn.narutoconnection.nativebridge.NativeCore
import kotlinx.coroutines.ensureActive
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import kotlin.coroutines.coroutineContext

data class ScanProgress(
    val phase: String,
    val done: Int,
    val total: Int,
    val current: String = "",
    val bytesDone: Long = 0,
    val bytesTotal: Long = 0,
) {
    val fraction: Float
        get() = when {
            bytesTotal > 0 -> (bytesDone.toDouble() / bytesTotal).toFloat().coerceIn(0f, 1f)
            total > 0 -> (done.toFloat() / total).coerceIn(0f, 1f)
            else -> 0f
        }
}

data class GameFile(val relPath: String, val uri: Uri, val size: Long, val lastModified: Long) {
    val name: String get() = relPath.substringAfterLast('/')
    val ext: String get() = name.substringAfterLast('.', "").lowercase()
}

/** Contract for the (future) ARM64 game module that a static recompilation would produce. */
object Arm64ModuleContract {
    const val LIB = "libnsc_game.so"
    const val MANIFEST = "manifest.json"
    const val ABI_VERSION = 1
    val REQUIRED_EXPORTS = arrayOf("nsc_abi_version", "nsc_game_main", "nsc_game_shutdown")
}

/**
 * Scans the NSConnection folder through SAF. Read-only: never writes into the source folder.
 * Produces reports/scan_latest.json.
 */
class GameScanner(private val ctx: Context, private val paths: Paths) {

    companion object {
        private const val TAG = "Scan"
        const val EXE_NAME = "NSUNSC.exe"
        val MARKERS = arrayOf(
            "CRI ADX2", "CRI Sofdec", "CRI File System", "CRIWARE", "CRI Middleware", "nus3bank", "NUS3", "NUCC",
            "xfbin", ".cpk", "Havok", "Bink", "Wwise", "FMOD", "PhysX", "DXBC", "vs_5_0", "ps_5_0", "cs_5_0",
            "SteamAPI_Init", "D3D12CreateDevice", "D3D11CreateDevice", "XInputGetState", "DirectSoundCreate",
            "XAudio2Create", "MFStartup", "CyberConnect2", "NARUTO",
        )
    }

    suspend fun scan(treeUri: Uri, fullHash: Boolean, onProgress: (ScanProgress) -> Unit): JSONObject {
        val started = System.currentTimeMillis()
        val report = JSONObject()
        report.put("schema", 1)
        report.put("startedAt", started)
        report.put("treeUri", treeUri.toString())
        report.put("fullHash", fullHash)

        // ---------------------------------------------------------------- 1. listing
        val files = ArrayList<GameFile>()
        val dirs = ArrayList<String>()
        listTree(treeUri, files, dirs, onProgress)
        report.put("fileCount", files.size)
        report.put("dirCount", dirs.size)
        report.put("totalBytes", files.sumOf { it.size })
        AppLog.i(TAG, "listing: ${files.size} files, ${dirs.size} dirs")

        // ---------------------------------------------------------------- 2. classify
        val exes = files.filter { it.ext == "exe" }
        val mainExe = exes.firstOrNull { it.name.equals(EXE_NAME, ignoreCase = true) }
        val cpks = files.filter { it.ext == "cpk" }
        val dlls = files.filter { it.ext == "dll" }
        report.put("executables", JSONArray(exes.map { JSONObject().put("path", it.relPath).put("size", it.size) }))
        report.put("dlls", JSONArray(dlls.map { JSONObject().put("path", it.relPath).put("size", it.size) }))
        val byExt = files.groupBy { it.ext.ifEmpty { "(tanpa)" } }
            .mapValues { (_, v) -> JSONObject().put("count", v.size).put("bytes", v.sumOf { it.size }) }
        report.put("extensions", JSONObject(byExt as Map<*, *>))

        // Steam layout seen on a real install (Pad 6 report, Dec 2026): data/launch, data/sim, data/disc.
        val hasDataLaunch = cpks.any { it.relPath.startsWith("data/launch/", true) }
        val hasDataWin32 = dirs.any { it.equals("data_win32", true) || it.endsWith("/data_win32", true) }
        val moddingApi = dirs.any { it.substringAfterLast('/').equals("moddingapi", true) } ||
            dlls.any { it.name.equals("d3dcompiler_47_o.dll", true) }
        report.put("hasDataLaunch", hasDataLaunch)
        report.put("hasDataWin32", hasDataWin32)
        report.put("moddingApiDetected", moddingApi)

        // ---------------------------------------------------------------- 3. exe audit
        val blockers = JSONArray()
        val warnings = JSONArray()
        if (mainExe == null) {
            blockers.put("$EXE_NAME tidak ditemukan di folder atau subfolder.")
        } else {
            onProgress(ScanProgress("Audit executable", 0, 1, mainExe.relPath))
            report.put("exePath", mainExe.relPath)
            report.put("exeSize", mainExe.size)
            val pe = withFd(mainExe.uri) { fd -> JSONObject(NativeCore.auditPe(fd)) }
            report.put("pe", pe ?: JSONObject().put("valid", false).put("error", "Tidak dapat membuka file."))
            val markers = withFd(mainExe.uri) { fd -> JSONObject(NativeCore.scanMarkers(fd, MARKERS, 512L shl 20)) }
            if (markers != null) report.put("exeMarkers", markers)
            onProgress(ScanProgress("Hash executable", 0, 1, mainExe.relPath, 0, mainExe.size))
            val hash = ctx.contentResolver.openInputStream(mainExe.uri)?.let { ins ->
                FileUtil.sha256(ins) { b -> onProgress(ScanProgress("Hash executable", 0, 1, mainExe.relPath, b, mainExe.size)) }
            }
            report.put("exeSha256", hash ?: "")
            val known = KnownBuilds.lookup(hash)
            report.put("knownBuild", known ?: "tidak ada di tabel build yang sudah diverifikasi")
            if (pe != null && pe.optBoolean("valid")) {
                if (pe.optString("machineName").startsWith("AMD64")) {
                    blockers.put("Executable adalah kode Windows x86-64; tidak dapat dieksekusi langsung oleh CPU ARM64 tanpa modul hasil rekompilasi.")
                }
            } else {
                blockers.put("Header PE $EXE_NAME tidak valid: ${pe?.optString("error")}")
            }
        }
        coroutineContext.ensureActive()

        // ---------------------------------------------------------------- 4. CPK archives
        if (cpks.isEmpty()) blockers.put("Tidak ada arsip .cpk (data game) yang ditemukan.")
        if (!hasDataLaunch) warnings.put("Folder data/launch dengan arsip .cpk tidak ditemukan; struktur folder mungkin tidak sesuai instalasi Steam.")
        val cpkArr = JSONArray()
        var cpkValid = 0
        var cpkEntriesTotal = 0L
        cpks.sortedByDescending { it.size }.forEachIndexed { i, f ->
            coroutineContext.ensureActive()
            onProgress(ScanProgress("Membaca TOC arsip CPK (ARM64 native)", i, cpks.size, f.relPath))
            val s = withFd(f.uri) { fd -> JSONObject(NativeCore.cpkSummary(fd, 0)) }
            val o = JSONObject().put("path", f.relPath).put("size", f.size)
            if (s != null) {
                o.put("valid", s.optBoolean("valid"))
                o.put("error", s.optString("error"))
                o.put("entries", s.optLong("entries"))
                o.put("compressedEntries", s.optLong("compressedEntries"))
                o.put("extractedBytes", s.optLong("extractedBytes"))
                o.put("headerMasked", s.optBoolean("headerMasked"))
                o.put("tocMasked", s.optBoolean("tocMasked"))
                o.put("outOfRange", s.optLong("outOfRange"))
                o.put("extensions", s.optJSONObject("extensions") ?: JSONObject())
                if (s.optBoolean("valid")) {
                    cpkValid++
                    cpkEntriesTotal += s.optLong("entries")
                }
            }
            cpkArr.put(o)
        }
        report.put("cpk", cpkArr)
        report.put("cpkValid", cpkValid)
        report.put("cpkEntriesTotal", cpkEntriesTotal)
        if (cpks.isNotEmpty() && cpkValid == 0) blockers.put("Tidak ada arsip CPK yang dapat dibaca.")
        else if (cpkValid < cpks.size) warnings.put("${cpks.size - cpkValid} arsip CPK gagal dibaca (lihat detail).")

        // ---------------------------------------------------------------- 5. asset probe (real game data through ARM64 code)
        val probeArr = JSONArray()
        cpks.sortedByDescending { it.size }.forEachIndexed { i, f ->
            coroutineContext.ensureActive()
            onProgress(ScanProgress("Uji pemuatan aset (sampel per tipe)", i, cpks.size, f.relPath))
            val p = withFd(f.uri) { fd -> JSONObject(NativeCore.assetProbe(fd, 4, i < 3)) }
            if (p != null) probeArr.put(p.put("path", f.relPath))
        }
        report.put("assetProbe", probeArr)

        // ---------------------------------------------------------------- 5b. engine asset layer (decrypt + XFBIN/NTP3/NUD)
        if (mainExe != null && cpks.isNotEmpty()) {
            coroutineContext.ensureActive()
            onProgress(ScanProgress("Mesin: dekripsi + XFBIN/NTP3/NUD (sampel)", 0, 1))
            val pfds = ArrayList<android.os.ParcelFileDescriptor>()
            try {
                val exePfd = ctx.contentResolver.openFileDescriptor(mainExe.uri, "r")
                if (exePfd != null) {
                    pfds += exePfd
                    val opened = cpks.mapNotNull { f -> ctx.contentResolver.openFileDescriptor(f.uri, "r")?.let { pfds += it; f.relPath to it.fd } }
                    val eng = JSONObject(NativeCore.engineVerifyAssets(exePfd.fd, opened.map { it.second }.toIntArray(),
                        opened.map { it.first }.toTypedArray(), 48))
                    report.put("engineAssets", eng)
                    if (!eng.optBoolean("keyFound")) warnings.put("Mesin: kunci dekripsi aset tidak ditemukan di $EXE_NAME (${eng.optString("keyError")}).")
                    else if (eng.optLong("readFailed") + eng.optLong("xfbinParseFailed") > 0) warnings.put("Mesin: sebagian sampel XFBIN gagal dibaca (lihat engineAssets.failures).")
                }
            } catch (t: Throwable) {
                AppLog.w(TAG, "engine asset verify failed", t)
                report.put("engineAssets", JSONObject().put("error", "${t.javaClass.simpleName}: ${t.message}"))
            } finally {
                pfds.forEach { runCatching { it.close() } }
            }
        }

        // ---------------------------------------------------------------- 6. hashes
        val hashTargets = if (fullHash) files.filter { it.ext in setOf("cpk", "exe", "dll") } else emptyList()
        if (hashTargets.isNotEmpty()) {
            val total = hashTargets.sumOf { it.size }
            var doneBytes = 0L
            val hashes = JSONObject()
            hashTargets.forEachIndexed { i, f ->
                coroutineContext.ensureActive()
                val base = doneBytes
                val h = ctx.contentResolver.openInputStream(f.uri)?.let { ins ->
                    FileUtil.sha256(ins) { b -> onProgress(ScanProgress("Hash SHA-256 file data", i, hashTargets.size, f.relPath, base + b, total)) }
                }
                doneBytes += f.size
                hashes.put(f.relPath, h ?: "")
            }
            report.put("sha256", hashes)
        }

        // ---------------------------------------------------------------- 7. essentials
        val missing = JSONArray()
        if (mainExe == null) missing.put(EXE_NAME)
        if (!hasDataLaunch) missing.put("data/launch/*.cpk")
        if (dlls.none { it.name.equals("steam_api64.dll", true) }) missing.put("steam_api64.dll (dipakai executable Steam)")
        report.put("missingEssentials", missing)
        report.put("referenceManifest", "Belum ada daftar referensi lengkap file resmi; yang diperiksa hanya file inti.")
        if (moddingApi) warnings.put("ModdingAPI (proxy d3dcompiler_47.dll) terdeteksi: ini kode mod Windows dan tidak dapat berjalan di Android ARM64.")

        // ---------------------------------------------------------------- 8. ARM64 module
        val arm = validateArm64Module(report.optString("exeSha256"))
        report.put("arm64Module", arm)
        if (!arm.optBoolean("valid")) blockers.put(arm.optString("reason"))

        val ready = blockers.length() == 0
        report.put("ready", ready)
        report.put("blockers", blockers)
        report.put("warnings", warnings)
        report.put("finishedAt", System.currentTimeMillis())
        report.put("elapsedMs", System.currentTimeMillis() - started)
        report.put("nativeAbi", JSONObject(NativeCore.abiInfo()))
        saveReport(report)
        onProgress(ScanProgress("Selesai", 1, 1))
        return report
    }

    fun validateArm64Module(exeSha: String): JSONObject {
        val o = JSONObject()
        val lib = File(paths.arm64Module, Arm64ModuleContract.LIB)
        val man = File(paths.arm64Module, Arm64ModuleContract.MANIFEST)
        o.put("expectedPath", lib.absolutePath)
        if (!lib.isFile) {
            o.put("valid", false)
            o.put("reason", "Modul game ARM64 (${Arm64ModuleContract.LIB}) belum ada. Belum tersedia hasil rekompilasi statis NSUNSC.exe yang terverifikasi, sehingga kode game tidak dapat dijalankan.")
            return o
        }
        val elf = try {
            android.os.ParcelFileDescriptor.open(lib, android.os.ParcelFileDescriptor.MODE_READ_ONLY).use { pfd ->
                JSONObject(NativeCore.auditElf(pfd.fd, Arm64ModuleContract.REQUIRED_EXPORTS))
            }
        } catch (t: Throwable) {
            JSONObject().put("valid", false).put("error", t.message)
        }
        o.put("elf", elf)
        if (!elf.optBoolean("valid")) {
            o.put("valid", false); o.put("reason", "Modul ARM64 tidak valid: ${elf.optString("error")}"); return o
        }
        if ((elf.optJSONArray("missingExports")?.length() ?: 0) > 0) {
            o.put("valid", false); o.put("reason", "Modul ARM64 tidak mengekspor simbol wajib: ${elf.optJSONArray("missingExports")}"); return o
        }
        if (!man.isFile) {
            o.put("valid", false); o.put("reason", "manifest.json modul ARM64 tidak ada."); return o
        }
        val m = try { JSONObject(man.readText()) } catch (t: Throwable) { JSONObject() }
        if (m.optInt("nscAbi") != Arm64ModuleContract.ABI_VERSION) {
            o.put("valid", false); o.put("reason", "Versi ABI modul (${m.optInt("nscAbi")}) tidak cocok dengan launcher (${Arm64ModuleContract.ABI_VERSION})."); return o
        }
        if (!m.optString("exeSha256").equals(exeSha, true)) {
            o.put("valid", false); o.put("reason", "Modul ARM64 dibuat untuk build executable lain (hash tidak cocok)."); return o
        }
        o.put("valid", true)
        o.put("reason", "Modul ARM64 valid dan cocok dengan executable.")
        return o
    }

    private fun saveReport(r: JSONObject) {
        val text = r.toString(2)
        File(paths.reports, "scan_latest.json").writeText(text)
        File(paths.reports, "scan_${r.optLong("startedAt")}.json").writeText(text)
        // keep the 10 most recent timestamped reports
        paths.reports.listFiles { f -> f.name.startsWith("scan_1") }?.sortedByDescending { it.name }?.drop(10)?.forEach { it.delete() }
    }

    fun loadLatest(): JSONObject? = try {
        File(paths.reports, "scan_latest.json").takeIf { it.isFile }?.let { JSONObject(it.readText()) }
    } catch (_: Throwable) { null }

    private inline fun <T> withFd(uri: Uri, block: (Int) -> T): T? = try {
        ctx.contentResolver.openFileDescriptor(uri, "r")?.use { pfd -> block(pfd.fd) }
    } catch (t: Throwable) {
        AppLog.w(TAG, "open $uri failed", t)
        null
    }

    private suspend fun listTree(tree: Uri, out: MutableList<GameFile>, dirs: MutableList<String>, onProgress: (ScanProgress) -> Unit) {
        val rootId = DocumentsContract.getTreeDocumentId(tree)
        val queue = ArrayDeque<Pair<String, String>>()  // docId, relPath
        queue.add(rootId to "")
        var visited = 0
        val cols = arrayOf(
            DocumentsContract.Document.COLUMN_DOCUMENT_ID,
            DocumentsContract.Document.COLUMN_DISPLAY_NAME,
            DocumentsContract.Document.COLUMN_MIME_TYPE,
            DocumentsContract.Document.COLUMN_SIZE,
            DocumentsContract.Document.COLUMN_LAST_MODIFIED,
        )
        while (queue.isNotEmpty()) {
            coroutineContext.ensureActive()
            val (docId, rel) = queue.removeFirst()
            visited++
            onProgress(ScanProgress("Mendaftar folder & file", visited, visited + queue.size, rel.ifEmpty { "/" }))
            val children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, docId)
            ctx.contentResolver.query(children, cols, null, null, null)?.use { c ->
                while (c.moveToNext()) {
                    val id = c.getString(0)
                    val name = c.getString(1) ?: continue
                    val mime = c.getString(2) ?: ""
                    val size = if (c.isNull(3)) 0L else c.getLong(3)
                    val mtime = if (c.isNull(4)) 0L else c.getLong(4)
                    val path = if (rel.isEmpty()) name else "$rel/$name"
                    if (mime == DocumentsContract.Document.MIME_TYPE_DIR) {
                        dirs += path
                        queue.add(id to path)
                    } else {
                        out += GameFile(path, DocumentsContract.buildDocumentUriUsingTree(tree, id), size, mtime)
                    }
                }
            }
        }
    }

    /** Lists files again (used by the save importer and the asset test screen). */
    suspend fun listFiles(tree: Uri): List<GameFile> {
        val out = ArrayList<GameFile>()
        listTree(tree, out, ArrayList()) {}
        return out
    }
}

/** SHA-256 → build label. Only builds verified on a real install are added here. */
object KnownBuilds {
    private val table: Map<String, String> = mapOf(
        // Reported from the owner's Xiaomi Pad 6 scan (Dec 2026): PE32+ x86-64, FileVersion 1.0.0.0,
        // link timestamp 2026-09-02, no DRM wrapper section.
        "cecf0405b5ac00b9b9c95e8ff594bde5f8543413b6308f74991c701218b20d1e" to "Steam PC, link 2026-09-02 (dilaporkan dari Pad 6)",
    )
    fun lookup(sha: String?): String? = sha?.let { table[it.lowercase()] }
}
