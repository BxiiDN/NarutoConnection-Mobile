package com.bxiidn.narutoconnection.core

import android.content.Context
import android.content.SharedPreferences

class Prefs(ctx: Context) {
    private val sp: SharedPreferences = ctx.getSharedPreferences("nsc", Context.MODE_PRIVATE)

    var gameTreeUri: String?
        get() = sp.getString("gameTreeUri", null)
        set(v) = sp.edit().putString("gameTreeUri", v).apply()

    /** "system" or the id of an imported driver. */
    var selectedDriver: String
        get() = sp.getString("selectedDriver", "system") ?: "system"
        set(v) = sp.edit().putString("selectedDriver", v).apply()

    var activeControlProfile: String
        get() = sp.getString("activeControlProfile", "default") ?: "default"
        set(v) = sp.edit().putString("activeControlProfile", v).apply()

    var activeSaveProfile: String
        get() = sp.getString("activeSaveProfile", "utama") ?: "utama"
        set(v) = sp.edit().putString("activeSaveProfile", v).apply()

    var autoSwitchOverlay: Boolean
        get() = sp.getBoolean("autoSwitchOverlay", true)
        set(v) = sp.edit().putBoolean("autoSwitchOverlay", v).apply()

    var autoBackupSaves: Boolean
        get() = sp.getBoolean("autoBackupSaves", true)
        set(v) = sp.edit().putBoolean("autoBackupSaves", v).apply()

    var lastScanAt: Long
        get() = sp.getLong("lastScanAt", 0)
        set(v) = sp.edit().putLong("lastScanAt", v).apply()

    // ---- Renderer settings (read by the native Vulkan renderer; see engine/render/renderer.h)
    /** Fraction of the 16:10 viewport rendered internally (0.5 .. 1.0). */
    var renderScale: Float
        get() = sp.getFloat("renderScale", 0.75f)
        set(v) = sp.edit().putFloat("renderScale", v.coerceIn(0.5f, 1.0f)).apply()

    /** 30 or 60. Higher caps are not offered. */
    var fpsCap: Int
        get() = sp.getInt("fpsCap", 60)
        set(v) = sp.edit().putInt("fpsCap", if (v <= 30) 30 else 60).apply()

    /** 0 = rendah (skip 2 top mips), 1 = sedang (skip 1), 2 = tinggi (full). */
    var textureQuality: Int
        get() = sp.getInt("textureQuality", 1)
        set(v) = sp.edit().putInt("textureQuality", v.coerceIn(0, 2)).apply()
    val textureMipSkip: Int get() = 2 - textureQuality

    /** true: 16:10 viewport with bars when the surface has another ratio; false: fill the surface. */
    var aspect16x10: Boolean
        get() = sp.getBoolean("aspect16x10", true)
        set(v) = sp.edit().putBoolean("aspect16x10", v).apply()

    /** 0 mati, 1 rendah (1024, 1 tap), 2 sedang (2048, PCF 3x3), 3 tinggi (2048, PCF 5x5). */
    var shadowQuality: Int
        get() = sp.getInt("shadowQuality", 2)
        set(v) = sp.edit().putInt("shadowQuality", v.coerceIn(0, 3)).apply()

    var fxaa: Boolean
        get() = sp.getBoolean("fxaa", true)
        set(v) = sp.edit().putBoolean("fxaa", v).apply()

    var bloom: Boolean
        get() = sp.getBoolean("bloom", true)
        set(v) = sp.edit().putBoolean("bloom", v).apply()

    /** Particle density: 0 rendah, 1 sedang, 2 tinggi. */
    var effectsQuality: Int
        get() = sp.getInt("effectsQuality", 1)
        set(v) = sp.edit().putInt("effectsQuality", v.coerceIn(0, 2)).apply()

    /** 1, 2, 4, 8 or 16; the renderer clamps it to what the driver supports. */
    var anisotropy: Int
        get() = sp.getInt("anisotropy", 4)
        set(v) = sp.edit().putInt("anisotropy", listOf(1, 2, 4, 8, 16).lastOrNull { it <= v } ?: 1).apply()

    /** 0 (off) .. 1: strength of the contrast-adaptive sharpening pass. */
    var sharpen: Float
        get() = sp.getFloat("sharpen", 0f)
        set(v) = sp.edit().putFloat("sharpen", v.coerceIn(0f, 1f)).apply()

    // ---- Launcher look
    var animateBackground: Boolean
        get() = sp.getBoolean("animateBackground", true)
        set(v) = sp.edit().putBoolean("animateBackground", v).apply()

    // ---- Engine runtime scene (procedural engine content; no game assets)
    /** -1 terakhir dipakai, 0 jelajah, 1 duel. */
    var runtimeMode: Int
        get() = sp.getInt("runtimeMode", 1)
        set(v) = sp.edit().putInt("runtimeMode", v.coerceIn(-1, 1)).apply()

    /** Engine archetypes: 0 Striker, 1 Brawler. */
    var playerArchetype: Int
        get() = sp.getInt("playerArchetype", 0)
        set(v) = sp.edit().putInt("playerArchetype", v.coerceIn(0, 1)).apply()

    var opponentArchetype: Int
        get() = sp.getInt("opponentArchetype", 1)
        set(v) = sp.edit().putInt("opponentArchetype", v.coerceIn(0, 1)).apply()

    /** 0 mudah, 1 normal, 2 sulit. */
    var aiLevel: Int
        get() = sp.getInt("aiLevel", 1)
        set(v) = sp.edit().putInt("aiLevel", v.coerceIn(0, 2)).apply()
}
