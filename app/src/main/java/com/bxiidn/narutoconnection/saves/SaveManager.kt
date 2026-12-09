package com.bxiidn.narutoconnection.saves

import android.content.Context
import android.net.Uri
import android.provider.OpenableColumns
import androidx.documentfile.provider.DocumentFile
import com.bxiidn.narutoconnection.core.AppLog
import com.bxiidn.narutoconnection.core.FileUtil
import com.bxiidn.narutoconnection.core.Paths
import com.bxiidn.narutoconnection.core.Prefs
import com.bxiidn.narutoconnection.nativebridge.NativeCore
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import java.io.OutputStream

data class SaveProfile(val name: String, val dir: File, val meta: JSONObject) {
    val files: List<File> get() = dir.listFiles { f -> f.isFile && f.name != "meta.json" }?.sortedBy { it.name } ?: emptyList()
    val verified: Boolean get() = meta.optBoolean("formatVerified", false)
}

/**
 * Game-save manager (in-game save data, not emulator save states).
 * Profiles live in files/saves/<profile>/. Every destructive operation makes a zip backup first.
 */
class SaveManager(private val ctx: Context, private val paths: Paths, private val prefs: Prefs) {
    companion object {
        private const val TAG = "Save"
        const val STEAM_APP_ID = "1020790"
        private const val MAX_FILE = 64L shl 20
        private const val MAX_FILES = 64
        private val FORBIDDEN_EXT = setOf("exe", "dll", "asi", "bat", "cmd", "ps1", "so", "apk", "jar", "dex")
    }

    fun profiles(): List<SaveProfile> {
        val list = paths.saves.listFiles { f -> f.isDirectory && !f.name.startsWith("_") }?.map { load(it) } ?: emptyList()
        if (list.isEmpty()) return listOf(create(prefs.activeSaveProfile))
        return list.sortedBy { it.name }
    }

    private fun load(dir: File): SaveProfile {
        val m = File(dir, "meta.json").takeIf { it.isFile }?.let { runCatching { JSONObject(it.readText()) }.getOrNull() } ?: JSONObject()
        return SaveProfile(dir.name, dir, m)
    }

    fun create(name: String): SaveProfile {
        val dir = File(paths.saves, sanitize(name)).apply { mkdirs() }
        val meta = File(dir, "meta.json")
        if (!meta.isFile) meta.writeText(JSONObject().put("createdAt", System.currentTimeMillis()).put("source", "kosong").toString(2))
        return load(dir)
    }

    fun setActive(name: String) { prefs.activeSaveProfile = name }

    fun backups(): List<File> = paths.saveBackups.listFiles { f -> f.extension == "zip" }?.sortedByDescending { it.lastModified() } ?: emptyList()

    /** Zips a profile into saves/_backup. Keeps the 30 most recent backups. */
    fun backup(profile: SaveProfile, reason: String): File? {
        if (profile.files.isEmpty()) return null
        val f = File(paths.saveBackups, "${profile.name}_${System.currentTimeMillis()}_${sanitize(reason)}.zip")
        f.outputStream().use { FileUtil.zipDir(profile.dir, it) }
        backups().drop(30).forEach { it.delete() }
        AppLog.i(TAG, "backup ${profile.name} -> ${f.name}")
        return f
    }

    fun restore(backup: File, into: String): Result<SaveProfile> = runCatching {
        val dest = File(paths.saves, sanitize(into))
        val current = load(dest.apply { mkdirs() })
        backup(current, "sebelum_restore")
        val staging = File(paths.tmp, "restore_${System.currentTimeMillis()}").apply { mkdirs() }
        try {
            backup.inputStream().use { FileUtil.unzip(it, staging, 512L shl 20) }
            dest.listFiles()?.forEach { it.deleteRecursively() }
            staging.listFiles()?.forEach { it.copyRecursively(File(dest, it.name), overwrite = true) }
        } finally { staging.deleteRecursively() }
        load(dest)
    }

    /**
     * Imports PC save files (Steam: userdata/<id>/1020790/remote) or community saves into a NEW
     * profile. The internal save format of STORM CONNECTIONS is not publicly documented, so the
     * import performs structural checks only and marks the profile as unverified.
     */
    fun importFiles(uris: List<Uri>, profileName: String, source: String): Result<SaveProfile> = runCatching {
        require(uris.isNotEmpty()) { "Tidak ada file dipilih." }
        require(uris.size <= MAX_FILES) { "Terlalu banyak file (${uris.size}); batas $MAX_FILES." }
        val target = File(paths.saves, sanitize(profileName))
        if (target.exists() && load(target).files.isNotEmpty()) backup(load(target), "sebelum_impor")
        val staging = File(paths.tmp, "saveimp_${System.currentTimeMillis()}").apply { mkdirs() }
        try {
            val checks = JSONArray()
            for (u in uris) {
                val name = displayName(u) ?: "save_${checks.length()}"
                val ext = name.substringAfterLast('.', "").lowercase()
                require(ext !in FORBIDDEN_EXT) { "File '$name' bukan data save (tipe $ext ditolak)." }
                val out = File(staging, sanitizeFile(name))
                ctx.contentResolver.openInputStream(u)?.use { ins -> out.outputStream().use { ins.copyTo(it) } }
                    ?: error("Tidak dapat membaca '$name'.")
                require(out.length() in 1..MAX_FILE) { "Ukuran '$name' tidak wajar (${out.length()} byte)." }
                val head = out.inputStream().use { s -> ByteArray(minOf(64L, out.length()).toInt()).also { s.read(it) } }
                checks.put(
                    JSONObject().put("name", out.name).put("size", out.length()).put("sha256", FileUtil.sha256(out))
                        .put("magic", NativeCore.identifyMagic(head)).put("entropyHint", entropyHint(out)),
                )
            }
            target.mkdirs()
            staging.listFiles()?.forEach { it.copyTo(File(target, it.name), overwrite = true) }
            val meta = JSONObject()
                .put("importedAt", System.currentTimeMillis())
                .put("source", source)
                .put("steamAppId", STEAM_APP_ID)
                .put("files", checks)
                .put("formatVerified", false)
                .put("formatNote", "Format internal save STORM CONNECTIONS belum terdokumentasi; hanya pemeriksaan struktur (ukuran, tipe, hash) yang dilakukan. Profil tidak diaktifkan otomatis.")
                .put("compat", compatAgainstActive(checks))
            File(target, "meta.json").writeText(meta.toString(2))
            AppLog.i(TAG, "imported ${checks.length()} save files into ${target.name}")
            load(target)
        } finally { staging.deleteRecursively() }
    }

    /** Imports every file of a picked folder (e.g. the Steam 'remote' folder). */
    fun importFolder(tree: Uri, profileName: String): Result<SaveProfile> = runCatching {
        val root = DocumentFile.fromTreeUri(ctx, tree) ?: error("Folder tidak dapat dibuka.")
        val files = root.listFiles().filter { it.isFile }.map { it.uri }
        importFiles(files, profileName, "folder:${root.name}").getOrThrow()
    }

    fun export(profile: SaveProfile, out: OutputStream) { out.use { FileUtil.zipDir(profile.dir, it, "${profile.name}/") } }

    fun delete(profile: SaveProfile) {
        backup(profile, "sebelum_hapus")
        profile.dir.deleteRecursively()
        if (prefs.activeSaveProfile == profile.name) prefs.activeSaveProfile = "utama"
    }

    private fun compatAgainstActive(checks: JSONArray): JSONObject {
        val active = profiles().firstOrNull { it.name == prefs.activeSaveProfile }
        val o = JSONObject()
        if (active == null || active.files.isEmpty()) return o.put("status", "tidak ada pembanding").put("detail", "Profil aktif kosong.")
        val newNames = (0 until checks.length()).map { checks.getJSONObject(it).getString("name") }.toSet()
        val oldNames = active.files.map { it.name }.toSet()
        return if (newNames == oldNames) o.put("status", "nama file sama dengan profil aktif")
        else o.put("status", "struktur berbeda").put("detail", "Baru: ${newNames.sorted()} — Aktif: ${oldNames.sorted()}")
    }

    private fun entropyHint(f: File): String {
        val buf = ByteArray(minOf(65536L, f.length()).toInt())
        f.inputStream().use { it.read(buf) }
        val counts = IntArray(256)
        buf.forEach { counts[it.toInt() and 0xFF]++ }
        var h = 0.0
        for (c in counts) if (c > 0) { val p = c.toDouble() / buf.size; h -= p * Math.log(p) / Math.log(2.0) }
        return when {
            h > 7.5 -> "tinggi (%.2f) — kemungkinan terenkripsi/terkompresi".format(h)
            h > 5.0 -> "sedang (%.2f)".format(h)
            else -> "rendah (%.2f)".format(h)
        }
    }

    private fun displayName(u: Uri): String? = ctx.contentResolver.query(u, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)
        ?.use { c -> if (c.moveToFirst()) c.getString(0) else null }

    private fun sanitize(n: String) = n.trim().replace(Regex("[^A-Za-z0-9 _-]"), "_").ifEmpty { "profil" }.take(40)
    private fun sanitizeFile(n: String) = n.replace(Regex("[/\\\\:*?\"<>|]"), "_").take(120)
}
