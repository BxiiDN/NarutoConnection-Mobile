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
}
