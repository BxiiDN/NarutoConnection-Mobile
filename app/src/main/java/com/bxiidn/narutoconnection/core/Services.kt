package com.bxiidn.narutoconnection.core

import android.app.Application
import com.bxiidn.narutoconnection.controls.ControlProfiles
import com.bxiidn.narutoconnection.driver.DriverManager
import com.bxiidn.narutoconnection.input.BluetoothPairing
import com.bxiidn.narutoconnection.input.InputHub
import com.bxiidn.narutoconnection.mods.ModManager
import com.bxiidn.narutoconnection.saves.SaveManager
import com.bxiidn.narutoconnection.scan.GameScanner
import java.io.File

/** Process-wide services for the launcher (main process only). */
class Services(app: Application) {
    val paths = Paths(app)
    val prefs = Prefs(app)
    val scanner = GameScanner(app, paths)
    val drivers = DriverManager(app, paths, prefs)
    val saves = SaveManager(app, paths, prefs)
    val mods = ModManager(app, paths)
    val controls = ControlProfiles(paths.controls)
    val input = InputHub(app, File(paths.config, "gamepad_map.json"))
    val bluetooth = BluetoothPairing(app)
}

class NscApplication : Application() {
    lateinit var services: Services
        private set

    override fun onCreate() {
        super.onCreate()
        // The ":gpuprobe" process only needs the native probe; skip launcher services there.
        val proc = Application.getProcessName()
        if (proc.endsWith(":gpuprobe") || proc.endsWith(":engine")) return
        services = Services(this)
        AppLog.init(services.paths.logs)
        AppLog.i("App", "start ${packageName} pid=${android.os.Process.myPid()}")
        val prev = Thread.getDefaultUncaughtExceptionHandler()
        Thread.setDefaultUncaughtExceptionHandler { t, e ->
            AppLog.e("Crash", "uncaught in ${t.name}", e)
            prev?.uncaughtException(t, e)
        }
    }
}
