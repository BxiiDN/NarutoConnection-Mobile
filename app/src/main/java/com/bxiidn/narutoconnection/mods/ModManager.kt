package com.bxiidn.narutoconnection.mods

import android.content.Context
import android.net.Uri
import android.provider.OpenableColumns
import com.bxiidn.narutoconnection.core.AppLog
import com.bxiidn.narutoconnection.core.FileUtil
import com.bxiidn.narutoconnection.core.Paths
import org.json.JSONArray
import org.json.JSONObject
import java.io.File

enum class ModKind(val label: String) {
    TEXTURE("Tekstur"),
    COSTUME("Kostum"),
    AUDIO("Audio"),
    CHARACTER("Karakter"),
    STAGE("Stage"),
    TEAM_ULTIMATE("Team Ultimate Jutsu"),
    INTERACTION("Interaksi khusus"),
    ASSET("Aset lain"),
    CODE("Kode Windows"),
}

enum class Support(val label: String, val canEnable: Boolean) {
    OVERLAY_READY("Penggantian aset lewat overlay (diterapkan saat runtime game tersedia)", true),
    NEEDS_MODDINGAPI("Butuh ModdingAPI (DLL Windows) — belum didukung di Android", false),
    CODE_UNSUPPORTED("Kode Windows (DLL/EXE) tidak dapat berjalan di Android ARM64", false),
    WRONG_GAME("Mod untuk game lain (bukan Storm Connections)", false),
}

data class ModInfo(
    val id: String,
    val name: String,
    val author: String,
    val version: String,
    val game: String,
    val description: String,
    val kinds: Set<ModKind>,
    val support: Support,
    val files: List<String>,       // overlay target paths (normalised, relative to game root)
    val enabled: Boolean,
    val order: Int,
)

/**
 * Mod manager. Imported packages are extracted into files/mods/<id>/ and never touch the
 * NSConnection folder. Asset mods are resolved into a virtual overlay table
 * (prepared/vfs_overlay.json) that maps game paths to replacement files.
 */
class ModManager(private val ctx: Context, private val paths: Paths) {
    companion object {
        private const val TAG = "Mods"
        private val CODE_EXT = setOf("dll", "exe", "asi", "so", "lua", "py", "bat", "cmd")
        private val AUDIO_EXT = setOf("nus3bank", "acb", "awb", "adx", "hca", "wav", "ogg", "bnsf")
        private val META_FILES = setOf("mod_config.ini", "mod_icon.png", "description.txt", "author.txt")
    }

    private val stateFile get() = File(paths.mods, "state.json")

    private fun readState(): JSONObject = runCatching { JSONObject(stateFile.readText()) }.getOrElse { JSONObject().put("order", JSONArray()).put("enabled", JSONObject()) }

    private fun writeState(s: JSONObject) {
        if (stateFile.isFile) stateFile.copyTo(File(paths.modBackups, "state_${System.currentTimeMillis()}.json"), overwrite = true)
        paths.modBackups.listFiles()?.sortedByDescending { it.name }?.drop(20)?.forEach { it.delete() }
        stateFile.writeText(s.toString(2))
        rebuildOverlay()
    }

    fun list(): List<ModInfo> {
        val st = readState()
        val order = st.optJSONArray("order") ?: JSONArray()
        val ids = (0 until order.length()).map { order.getString(it) }.toMutableList()
        val dirs = paths.mods.listFiles { f -> f.isDirectory && !f.name.startsWith("_") }?.map { it.name } ?: emptyList()
        dirs.filter { it !in ids }.forEach { ids += it }
        val enabled = st.optJSONObject("enabled") ?: JSONObject()
        return ids.filter { it in dirs }.mapIndexed { i, id -> inspect(File(paths.mods, id), enabled.optBoolean(id, false), i) }
    }

    private fun inspect(dir: File, enabledFlag: Boolean, order: Int): ModInfo {
        val ini = dir.walkTopDown().firstOrNull { it.name.equals("mod_config.ini", true) }?.let { parseIni(it) } ?: emptyMap()
        val all = dir.walkTopDown().filter { it.isFile }.map { it.relativeTo(dir).path.replace('\\', '/') }.toList()
        val lower = all.map { it.lowercase() }
        val kinds = HashSet<ModKind>()
        if (lower.any { it.substringAfterLast('.') in CODE_EXT } || lower.any { it.contains("moddingapi/") && it.endsWith(".dll") }) kinds += ModKind.CODE
        if (lower.any { it.endsWith("character_config.ini") }) kinds += ModKind.CHARACTER
        if (lower.any { it.endsWith("stage_config.ini") }) kinds += ModKind.STAGE
        if (lower.any { it.endsWith("model_config.ini") }) kinds += ModKind.COSTUME
        if (lower.any { it.endsWith("tuj_config.ini") }) kinds += ModKind.TEAM_ULTIMATE
        if (lower.any { it.endsWith("specialinteraction_config.ini") }) kinds += ModKind.INTERACTION
        if (lower.any { it.substringAfterLast('.') in AUDIO_EXT }) kinds += ModKind.AUDIO
        if (lower.any { it.endsWith(".dds") || it.endsWith(".png") && !it.endsWith("mod_icon.png") || it.contains("/tex") }) kinds += ModKind.TEXTURE
        if (lower.any { it.endsWith(".xfbin") || it.endsWith(".cpk") } && kinds.isEmpty()) kinds += ModKind.ASSET
        val game = ini["Game"] ?: ""
        val support = when {
            game.isNotEmpty() && !game.equals("NSC", true) && !game.equals("NSUNSC", true) -> Support.WRONG_GAME
            ModKind.CODE in kinds -> Support.CODE_UNSUPPORTED
            kinds.any { it == ModKind.CHARACTER || it == ModKind.STAGE || it == ModKind.TEAM_ULTIMATE || it == ModKind.INTERACTION } -> Support.NEEDS_MODDINGAPI
            ModKind.COSTUME in kinds && lower.any { it.endsWith("model_config.ini") } -> Support.NEEDS_MODDINGAPI
            else -> Support.OVERLAY_READY
        }
        val targets = all.filter { p -> p.substringAfterLast('/').lowercase() !in META_FILES && !p.lowercase().endsWith(".ini") }
            .map { normaliseTarget(it) }
        return ModInfo(
            dir.name, ini["ModName"] ?: dir.name, ini["Author"] ?: "-", ini["Version"] ?: "-", game.ifEmpty { "tidak disebut" },
            ini["Description"] ?: "", kinds.ifEmpty { setOf(ModKind.ASSET) }, support, targets,
            enabledFlag && support.canEnable, order,
        )
    }

    /** Strips a leading wrapper folder so "MyMod/data_win32/x.cpk" -> "data_win32/x.cpk". */
    private fun normaliseTarget(p: String): String {
        val l = p.lowercase()
        val anchors = listOf("data_win32/", "data/", "sound/", "movie/")
        for (a in anchors) {
            val i = l.indexOf(a)
            if (i >= 0) return l.substring(i)
        }
        return l
    }

    fun import(uri: Uri): Result<ModInfo> = runCatching {
        val name = displayName(uri) ?: "mod.zip"
        val ext = name.substringAfterLast('.', "").lowercase()
        require(ext in setOf("nsc", "ensc", "zip", "uns", "unse")) { "Format '$ext' tidak didukung. Gunakan .nsc, .ensc, .uns, .unse atau .zip." }
        val base = name.substringBeforeLast('.').replace(Regex("[^A-Za-z0-9 _.-]"), "_").take(48).ifEmpty { "mod" }
        var id = base
        var n = 2
        while (File(paths.mods, id).exists()) id = "${base}_${n++}"
        val dest = File(paths.mods, id).apply { mkdirs() }
        try {
            ctx.contentResolver.openInputStream(uri)?.use { FileUtil.unzip(it, dest, 8L shl 30) } ?: error("Tidak dapat membuka paket.")
        } catch (t: Throwable) {
            dest.deleteRecursively()
            throw IllegalStateException("Paket bukan arsip ZIP yang valid (${t.message}). Paket .ensc terenkripsi belum dapat dibuka.", t)
        }
        val st = readState()
        st.getJSONArray("order").put(id)
        st.getJSONObject("enabled").put(id, false)
        writeState(st)
        AppLog.i(TAG, "imported mod $id")
        list().first { it.id == id }
    }

    fun setEnabled(id: String, on: Boolean): String? {
        val m = list().firstOrNull { it.id == id } ?: return "Mod tidak ditemukan."
        if (on && !m.support.canEnable) return m.support.label
        val st = readState()
        st.getJSONObject("enabled").put(id, on)
        writeState(st)
        return null
    }

    fun move(id: String, delta: Int) {
        val ids = list().map { it.id }.toMutableList()
        val i = ids.indexOf(id)
        val j = (i + delta).coerceIn(0, ids.size - 1)
        if (i < 0 || i == j) return
        ids.removeAt(i); ids.add(j, id)
        val st = readState()
        st.put("order", JSONArray(ids))
        writeState(st)
    }

    fun remove(id: String) {
        File(paths.mods, id).deleteRecursively()
        val st = readState()
        st.put("order", JSONArray(list().map { it.id }.filter { it != id }))
        st.getJSONObject("enabled").remove(id)
        writeState(st)
    }

    fun disableAll() {
        val st = readState()
        st.put("enabled", JSONObject())
        writeState(st)
    }

    fun stateBackups(): List<File> = paths.modBackups.listFiles()?.sortedByDescending { it.name } ?: emptyList()

    fun restoreState(f: File) {
        val s = JSONObject(f.readText())
        writeState(s)
    }

    /** path -> list of enabled mod ids providing it (load order; last wins). */
    fun conflicts(): Map<String, List<String>> {
        val owners = LinkedHashMap<String, MutableList<String>>()
        list().filter { it.enabled }.forEach { m -> m.files.forEach { owners.getOrPut(it) { ArrayList() } += m.name } }
        return owners.filterValues { it.size > 1 }
    }

    /** Writes prepared/vfs_overlay.json: game path -> absolute replacement file (last in load order wins). */
    fun rebuildOverlay(): File {
        val table = JSONObject()
        val mods = list().filter { it.enabled && it.support == Support.OVERLAY_READY }
        for (m in mods) {
            val dir = File(paths.mods, m.id)
            dir.walkTopDown().filter { it.isFile }.forEach { f ->
                val rel = f.relativeTo(dir).path.replace('\\', '/')
                if (rel.substringAfterLast('/').lowercase() in META_FILES || rel.lowercase().endsWith(".ini")) return@forEach
                table.put(normaliseTarget(rel), JSONObject().put("file", f.absolutePath).put("mod", m.id).put("size", f.length()))
            }
        }
        val out = File(paths.prepared, "vfs_overlay.json")
        out.writeText(JSONObject().put("format", "nsc-vfs-overlay").put("version", 1).put("generatedAt", System.currentTimeMillis())
            .put("note", "Dibaca oleh runtime game; file asli di NSConnection tidak diubah.").put("entries", table).toString(2))
        return out
    }

    private fun parseIni(f: File): Map<String, String> {
        val m = HashMap<String, String>()
        runCatching {
            f.readLines().forEach { line ->
                val t = line.trim().removePrefix("﻿")
                if (t.startsWith("[") || t.startsWith(";") || !t.contains('=')) return@forEach
                m[t.substringBefore('=').trim()] = t.substringAfter('=').trim()
            }
        }
        return m
    }

    private fun displayName(u: Uri): String? = ctx.contentResolver.query(u, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)
        ?.use { c -> if (c.moveToFirst()) c.getString(0) else null }
}
