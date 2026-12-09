package com.bxiidn.narutoconnection.nativebridge

/** libnscore.so — native ARM64 auditors for the game's PC files (PE, ELF, CPK, XFBIN). */
object NativeCore {
    init { System.loadLibrary("nscore") }

    @JvmStatic external fun abiInfo(): String
    @JvmStatic external fun auditPe(fd: Int): String
    @JvmStatic external fun auditElf(fd: Int, wantExports: Array<String>): String
    @JvmStatic external fun scanMarkers(fd: Int, markers: Array<String>, maxBytes: Long): String
    @JvmStatic external fun cpkSummary(fd: Int, maxEntries: Int): String
    @JvmStatic external fun assetProbe(fd: Int, samplePerExt: Int, deep: Boolean): String
    @JvmStatic external fun inspectXfbin(fd: Int): String
    @JvmStatic external fun identifyMagic(bytes: ByteArray): String
}
