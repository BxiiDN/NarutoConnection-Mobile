package com.bxiidn.narutoconnection.driver

import android.app.Service
import android.content.Intent
import android.os.IBinder
import android.os.Process
import com.bxiidn.narutoconnection.nativebridge.VkProbe
import org.json.JSONObject
import java.io.File

/**
 * Runs in android:process=":gpuprobe". Loads the selected Vulkan driver (system or a custom
 * Turnip via libadrenotools), runs the probe, writes the report and terminates the process so
 * the driver is fully unloaded. The system driver on the device is never modified.
 */
class GpuProbeService : Service() {
    companion object {
        const val EXTRA_OUT = "out"
        const val EXTRA_CUSTOM = "custom"
        const val EXTRA_DRIVER_DIR = "driverDir"
        const val EXTRA_DRIVER_NAME = "driverName"
        const val EXTRA_WORKLOAD = "workload"
        const val EXTRA_ITER = "iterations"
        const val EXTRA_MODE = "mode"            // "probe" (default) or "selftest"
        const val EXTRA_CACHE = "pipelineCache"
        const val EXTRA_SCALE = "renderScale"
        const val EXTRA_FPS = "fpsCap"
        const val EXTRA_MIPSKIP = "mipSkip"
    }

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        val i = intent ?: run { stopSelf(); return START_NOT_STICKY }
        val out = File(i.getStringExtra(EXTRA_OUT) ?: run { stopSelf(); return START_NOT_STICKY })
        Thread({
            val json = try {
                val tmp = File(cacheDir, "gpuprobe_tmp").apply { mkdirs() }.absolutePath + "/"
                val raw = if (i.getStringExtra(EXTRA_MODE) == "selftest") VkProbe.rendererSelfTest(
                    i.getBooleanExtra(EXTRA_CUSTOM, false),
                    applicationInfo.nativeLibraryDir,
                    i.getStringExtra(EXTRA_DRIVER_DIR) ?: "",
                    i.getStringExtra(EXTRA_DRIVER_NAME) ?: "",
                    tmp,
                    i.getStringExtra(EXTRA_CACHE) ?: "",
                    i.getFloatExtra(EXTRA_SCALE, 1f),
                    i.getIntExtra(EXTRA_FPS, 60),
                    i.getIntExtra(EXTRA_MIPSKIP, 0),
                ) else VkProbe.run(
                    i.getBooleanExtra(EXTRA_CUSTOM, false),
                    applicationInfo.nativeLibraryDir,
                    i.getStringExtra(EXTRA_DRIVER_DIR) ?: "",
                    i.getStringExtra(EXTRA_DRIVER_NAME) ?: "",
                    tmp,
                    i.getIntExtra(EXTRA_WORKLOAD, 32),
                    i.getIntExtra(EXTRA_ITER, 30),
                )
                JSONObject(raw).put("adrenotoolsLinked", VkProbe.hasAdrenotools()).put("pid", Process.myPid())
            } catch (t: Throwable) {
                JSONObject().put("ok", false).put("error", "Pengecualian: ${t.javaClass.simpleName}: ${t.message}")
            }
            try {
                val tmp = File(out.parentFile, out.name + ".part")
                tmp.writeText(json.toString(2))
                tmp.renameTo(out)
            } finally {
                stopSelf()
                Process.killProcess(Process.myPid())
            }
        }, "gpuprobe").start()
        return START_NOT_STICKY
    }
}
