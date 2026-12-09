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
}
