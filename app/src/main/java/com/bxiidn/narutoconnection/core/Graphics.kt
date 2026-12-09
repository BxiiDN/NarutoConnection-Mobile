package com.bxiidn.narutoconnection.core

/**
 * Graphics options. Every option states whether a real implementation exists today.
 * None of them can be applied until an ARM64 game renderer exists, so all are locked with a reason.
 */
data class GraphicsOption(
    val id: String,
    val label: String,
    val choices: List<String>,
    val hemat: String,
    val seimbang: String,
    val kualitas: String,
    val available: Boolean,
    val reason: String,
)

object GraphicsCatalog {
    private const val NO_RENDERER = "Belum tersedia: renderer game ARM64 belum ada karena modul NSUNSC ARM64 belum ada."

    val options = listOf(
        GraphicsOption("internalRes", "Resolusi internal", listOf("720p", "900p", "1080p", "1440p"), "720p", "900p", "1080p", false, NO_RENDERER),
        GraphicsOption("renderScale", "Render scale", listOf("50%", "67%", "75%", "100%"), "67%", "75%", "100%", false, NO_RENDERER),
        GraphicsOption("aspect", "Rasio layar", listOf("16:9 asli (bingkai)", "16:10 tanpa peregangan"), "16:9 asli (bingkai)", "16:9 asli (bingkai)", "16:9 asli (bingkai)", false,
            "Default 16:9 asli. 16:10 baru akan dibuka setelah kamera dan HUD game terbukti mendukungnya."),
        GraphicsOption("fps", "Batas FPS", listOf("30", "60"), "30", "60", "60", false,
            "$NO_RENDERER FPS di atas 60 tidak ditawarkan: belum diuji dan simulasi/timer game belum terbukti lepas dari frame rate."),
        GraphicsOption("vsync", "VSync", listOf("Mati", "Nyala"), "Nyala", "Nyala", "Nyala", false, NO_RENDERER),
        GraphicsOption("pacing", "Frame pacing", listOf("Swappy", "Mati"), "Swappy", "Swappy", "Swappy", false, NO_RENDERER),
        GraphicsOption("texture", "Kualitas tekstur", listOf("Rendah", "Sedang", "Tinggi"), "Rendah", "Sedang", "Tinggi", false, NO_RENDERER),
        GraphicsOption("aniso", "Anisotropic filtering", listOf("1x", "2x", "4x", "8x", "16x"), "2x", "4x", "8x", false, NO_RENDERER),
        GraphicsOption("aa", "Anti-aliasing", listOf("Mati", "FXAA", "MSAA 2x", "MSAA 4x"), "Mati", "FXAA", "MSAA 2x", false, NO_RENDERER),
        GraphicsOption("shadow", "Bayangan", listOf("Mati", "Rendah", "Sedang", "Tinggi"), "Rendah", "Sedang", "Tinggi", false, NO_RENDERER),
        GraphicsOption("effects", "Efek", listOf("Rendah", "Sedang", "Tinggi"), "Rendah", "Sedang", "Tinggi", false, NO_RENDERER),
        GraphicsOption("motionBlur", "Motion blur", listOf("Mati", "Nyala"), "Mati", "Mati", "Nyala", false, NO_RENDERER),
        GraphicsOption("bloom", "Bloom", listOf("Mati", "Nyala"), "Mati", "Nyala", "Nyala", false, NO_RENDERER),
        GraphicsOption("shaderCache", "Shader cache", listOf("Nyala"), "Nyala", "Nyala", "Nyala", false,
            "Folder cache sudah disiapkan terpisah, tetapi belum ada shader game yang dapat dikompilasi."),
    )
}
