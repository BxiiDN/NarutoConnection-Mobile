package com.bxiidn.narutoconnection.core

import android.content.Context
import java.io.File

/**
 * App-private layout. The user's NSConnection folder is never written to:
 * everything the launcher produces lives here, separated by purpose.
 */
class Paths(ctx: Context) {
    val root: File = ctx.filesDir
    val prepared = dir(root, "prepared")          // hasil persiapan (manifest, modul ARM64 bila ada)
    val arm64Module = dir(prepared, "arm64")      // tempat libnsc_game.so + manifest.json
    val config = dir(root, "config")              // grafis, kontrol, input
    val controls = dir(config, "controls")
    val background = File(config, "background.img") // gambar latar pilihan pengguna (hanya di perangkat)
    val saves = dir(root, "saves")                // profil save game
    val saveBackups = dir(saves, "_backup")
    val mods = dir(root, "mods")                  // paket mod yang diimpor
    val engineAssets = dir(root, "engine_assets") // aset terbuka milik pengguna untuk engine (OBJ/WAV/TGA)
    val modBackups = dir(mods, "_state_backup")
    val drivers = dir(root, "drivers")            // driver Vulkan yang diimpor (Turnip)
    val reports = dir(root, "reports")            // hasil scan, uji driver, uji aset
    val logs = dir(root, "logs")
    val cache: File = dir(ctx.cacheDir, "nsc")    // cache sementara (shader cache renderer kelak)
    val shaderCache = dir(cache, "shader")
    val tmp = dir(ctx.cacheDir, "tmp")

    companion object {
        private fun dir(parent: File, name: String): File = File(parent, name).apply { mkdirs() }
    }
}
