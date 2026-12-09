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
}
