package com.bxiidn.narutoconnection.nativebridge

/** libnscvkprobe.so — loaded ONLY in the isolated ":gpuprobe" process. */
object VkProbe {
    init { System.loadLibrary("nscvkprobe") }

    @JvmStatic external fun run(
        custom: Boolean,
        nativeLibDir: String,
        driverDir: String,
        driverName: String,
        tmpDir: String,
        workloadMiB: Int,
        iterations: Int,
    ): String

    @JvmStatic external fun hasAdrenotools(): Boolean

    /** Native renderer self-test (procedural content) on the chosen driver; JSON report. */
    @JvmStatic external fun rendererSelfTest(
        custom: Boolean,
        nativeLibDir: String,
        driverDir: String,
        driverName: String,
        tmpDir: String,
        pipelineCachePath: String,
        renderScale: Float,
        fpsCap: Int,
        mipSkip: Int,
    ): String
}
