package com.bxiidn.narutoconnection.core

/**
 * Graphics options. Every option states whether a real implementation exists today in the native
 * Vulkan renderer (engine/render). Options without an implementation stay locked with a reason.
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
    private const val NOT_IN_RENDERER = "Belum diimplementasikan di renderer Vulkan native; opsi dibuka setelah fiturnya ada dan teruji."

    /** Options with available=true are persisted in Prefs and applied by the native renderer. */
    val options = listOf(
        GraphicsOption("renderScale", "Render scale", listOf("50%", "67%", "75%", "100%"), "50%", "75%", "100%", true,
            "Target internal = viewport 16:10 x skala, lalu di-blit ke layar."),
        GraphicsOption("fps", "Batas FPS", listOf("30", "60"), "30", "60", "60", true,
            "VSync FIFO + pembatas waktu frame. FPS di atas 60 tidak ditawarkan."),
        GraphicsOption("texture", "Kualitas tekstur", listOf("Rendah", "Sedang", "Tinggi"), "Rendah", "Sedang", "Tinggi", true,
            "Rendah/Sedang membuang 2/1 level mip teratas saat unggah (hemat VRAM)."),
        GraphicsOption("aspect", "Rasio layar", listOf("16:10", "Penuh"), "16:10", "16:10", "16:10", true,
            "16:10: viewport 16:10 dengan bingkai bila rasio layar berbeda (Pad 6 = 16:10, tanpa bingkai)."),
        GraphicsOption("aniso", "Anisotropic filtering", listOf("1x", "2x", "4x", "8x", "16x"), "2x", "4x", "8x", false, NOT_IN_RENDERER),
        GraphicsOption("aa", "Anti-aliasing", listOf("Mati", "FXAA"), "FXAA", "FXAA", "FXAA", true,
            "FXAA pasca-proses pada resolusi internal (MSAA belum diimplementasikan)."),
        GraphicsOption("shadow", "Bayangan", listOf("Mati", "Rendah", "Sedang", "Tinggi"), "Rendah", "Sedang", "Tinggi", true,
            "Shadow map matahari: Rendah 1024 px 1 tap, Sedang 2048 px PCF 3x3, Tinggi 2048 px PCF 5x5."),
        GraphicsOption("effects", "Efek", listOf("Rendah", "Sedang", "Tinggi"), "Rendah", "Sedang", "Tinggi", true,
            "Kepadatan partikel (CPU, billboard): 35% / 70% / 100% laju emisi."),
        GraphicsOption("bloom", "Bloom", listOf("Mati", "Nyala"), "Mati", "Nyala", "Nyala", true,
            "Bright-pass + blur Gaussian terpisah pada 1/4 (Hemat/Seimbang) atau 1/2 resolusi; tonemap ACES selalu aktif."),
        GraphicsOption("motionBlur", "Motion blur", listOf("Mati", "Nyala"), "Mati", "Mati", "Nyala", false, NOT_IN_RENDERER),
        GraphicsOption("shaderCache", "Shader cache", listOf("Nyala"), "Nyala", "Nyala", "Nyala", true,
            "VkPipelineCache disimpan per driver di folder cache shader dan dimuat ulang saat renderer dibuat."),
    )

    fun current(id: String, p: Prefs): String = when (id) {
        "renderScale" -> "${(p.renderScale * 100).toInt()}%"
        "fps" -> p.fpsCap.toString()
        "texture" -> listOf("Rendah", "Sedang", "Tinggi")[p.textureQuality]
        "aspect" -> if (p.aspect16x10) "16:10" else "Penuh"
        "aa" -> if (p.fxaa) "FXAA" else "Mati"
        "shadow" -> listOf("Mati", "Rendah", "Sedang", "Tinggi")[p.shadowQuality]
        "effects" -> listOf("Rendah", "Sedang", "Tinggi")[p.effectsQuality]
        "bloom" -> if (p.bloom) "Nyala" else "Mati"
        "shaderCache" -> "Nyala"
        else -> ""
    }

    fun apply(id: String, choice: String, p: Prefs) {
        when (id) {
            "renderScale" -> p.renderScale = choice.removeSuffix("%").toFloat() / 100f
            "fps" -> p.fpsCap = choice.toInt()
            "texture" -> p.textureQuality = listOf("Rendah", "Sedang", "Tinggi").indexOf(choice).coerceAtLeast(0)
            "aspect" -> p.aspect16x10 = choice == "16:10"
            "aa" -> p.fxaa = choice == "FXAA"
            "shadow" -> p.shadowQuality = listOf("Mati", "Rendah", "Sedang", "Tinggi").indexOf(choice).coerceAtLeast(0)
            "effects" -> p.effectsQuality = listOf("Rendah", "Sedang", "Tinggi").indexOf(choice).coerceAtLeast(0)
            "bloom" -> p.bloom = choice == "Nyala"
        }
    }
}
