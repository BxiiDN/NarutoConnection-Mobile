package com.bxiidn.narutoconnection.nativebridge

import android.view.Surface

/** Native engine runtime (libnscvkprobe.so) — loaded only in the isolated ":engine" process. */
object EngineRuntime {
    init { System.loadLibrary("nscvkprobe") }

    /** Opens the Vulkan driver, starts AAudio and the render thread. Returns "" on success, else an error. */
    @JvmStatic external fun nativeStart(
        custom: Boolean, nativeLibDir: String, driverDir: String, driverName: String, tmpDir: String,
        pipelineCachePath: String, renderScale: Float, fpsCap: Int, mipSkip: Int, aspect16x10: Boolean, thermalAuto: Boolean,
        shadowQuality: Int, fxaa: Boolean, bloom: Boolean, effectsQuality: Int,
        savePath: String, modOverlayPath: String, assetDir: String,
        startMode: Int, playerArchetype: Int, opponentArchetype: Int, aiLevel: Int,
        anisotropy: Int, sharpen: Float,
    ): String
    @JvmStatic external fun nativeSurface(surface: Surface?, width: Int, height: Int)
    @JvmStatic external fun nativePause(paused: Boolean)
    @JvmStatic external fun nativeTouches(ids: IntArray, xy: FloatArray, count: Int)
    @JvmStatic external fun nativeAxis(index: Int, value: Float)
    @JvmStatic external fun nativeButton(bit: Int, down: Boolean)
    @JvmStatic external fun nativeTone(hz: Float)
    /** JSON: fps, frame time, CPU/RAM, temperatures, GPU busy, thermal level, status. */
    @JvmStatic external fun nativeDiagnostics(): String
    @JvmStatic external fun nativeStop()
    /** Mounts the user's own NSUNSC.exe + CPK archives (fds stay owned by the caller) for the game file viewer. JSON summary. */
    @JvmStatic external fun nativeMountGame(exeFd: Int, cpkFds: IntArray, relPaths: Array<String>): String
    /** Viewer selection: category 0 = karakter, 1 = arena; delta -1/+1 = sebelumnya/berikutnya, 0 = muat ulang. */
    @JvmStatic external fun nativeViewerSelect(category: Int, delta: Int)
}
