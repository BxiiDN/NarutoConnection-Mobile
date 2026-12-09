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
        GraphicsOption("aa", "Anti-aliasing", listOf("Mati", "FXAA", "MSAA 2x", "MSAA 4x"), "Mati", "FXAA", "MSAA 2x", false, NOT_IN_RENDERER),
        GraphicsOption("shadow", "Bayangan", listOf("Mati", "Rendah", "Sedang", "Tinggi"), "Rendah", "Sedang", "Tinggi", false, NOT_IN_RENDERER),
        GraphicsOption("effects", "Efek", listOf("Rendah", "Sedang", "Tinggi"), "Rendah", "Sedang", "Tinggi", false, NOT_IN_RENDERER),
        GraphicsOption("motionBlur", "Motion blur", listOf("Mati", "Nyala"), "Mati", "Mati", "Nyala", false, NOT_IN_RENDERER),
        GraphicsOption("bloom", "Bloom", listOf("Mati", "Nyala"), "Mati", "Nyala", "Nyala", false, NOT_IN_RENDERER),
        GraphicsOption("shaderCache", "Shader cache", listOf("Nyala"), "Nyala", "Nyala", "Nyala", true,
            "VkPipelineCache disimpan per driver di folder cache shader dan dimuat ulang saat renderer dibuat."),
    )

    fun current(id: String, p: Prefs): String = when (id) {
        "renderScale" -> "${(p.renderScale * 100).toInt()}%"
        "fps" -> p.fpsCap.toString()
        "texture" -> listOf("Rendah", "Sedang", "Tinggi")[p.textureQuality]
        "aspect" -> if (p.aspect16x10) "16:10" else "Penuh"
        "shaderCache" -> "Nyala"
        else -> ""
    }

    fun apply(id: String, choice: String, p: Prefs) {
        when (id) {
            "renderScale" -> p.renderScale = choice.removeSuffix("%").toFloat() / 100f
            "fps" -> p.fpsCap = choice.toInt()
            "texture" -> p.textureQuality = listOf("Rendah", "Sedang", "Tinggi").indexOf(choice).coerceAtLeast(0)
            "aspect" -> p.aspect16x10 = choice == "16:10"
        }
    }
}
