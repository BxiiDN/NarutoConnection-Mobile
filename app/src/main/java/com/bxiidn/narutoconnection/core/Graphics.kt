package com.bxiidn.narutoconnection.core

import kotlin.math.abs
import kotlin.math.roundToInt

/**
 * The graphics settings as one value, so the Graphics screen can edit a draft and write it with "Apply".
 * Every field here is consumed by the native Vulkan renderer (engine/render). Options the renderer does
 * not have are listed in [NOT_IMPLEMENTED] and shown as locked; they are never stored or pretended.
 */
data class GraphicsDraft(
    val renderScale: Float,
    val fpsCap: Int,
    val textureQuality: Int,
    val aspect16x10: Boolean,
    val anisotropy: Int,
    val fxaa: Boolean,
    val shadowQuality: Int,
    val effectsQuality: Int,
    val bloom: Boolean,
    val sharpen: Float,
) {
    fun save(p: Prefs) {
        p.renderScale = renderScale; p.fpsCap = fpsCap; p.textureQuality = textureQuality; p.aspect16x10 = aspect16x10
        p.anisotropy = anisotropy; p.fxaa = fxaa; p.shadowQuality = shadowQuality; p.effectsQuality = effectsQuality
        p.bloom = bloom; p.sharpen = sharpen
    }

    /** Name of the preset these values equal, or "Custom". The aspect ratio is a screen choice, not a quality one. */
    val presetName: String
        get() = PRESETS.entries.firstOrNull { (_, v) -> v.copy(aspect16x10 = aspect16x10).sameAs(this) }?.key ?: CUSTOM

    private fun sameAs(o: GraphicsDraft) = abs(renderScale - o.renderScale) < 0.005f && abs(sharpen - o.sharpen) < 0.005f &&
        copy(renderScale = 0f, sharpen = 0f) == o.copy(renderScale = 0f, sharpen = 0f)

    companion object {
        const val CUSTOM = "Custom"

        /** "Balanced" equals the defaults in [Prefs], so an existing install keeps its picture. */
        val PRESETS: Map<String, GraphicsDraft> = linkedMapOf(
            "Performance" to GraphicsDraft(0.5f, 30, 0, true, 2, true, 1, 0, false, 0f),
            "Balanced" to GraphicsDraft(0.75f, 60, 1, true, 4, true, 2, 1, true, 0f),
            "Quality" to GraphicsDraft(0.9f, 60, 2, true, 8, true, 2, 2, true, 0.25f),
            "Ultra" to GraphicsDraft(1.0f, 60, 2, true, 16, true, 3, 2, true, 0.35f),
        )
        val DEFAULT = PRESETS.getValue("Balanced")

        fun load(p: Prefs) = GraphicsDraft(p.renderScale, p.fpsCap, p.textureQuality, p.aspect16x10, p.anisotropy, p.fxaa,
            p.shadowQuality, p.effectsQuality, p.bloom, p.sharpen)

        /** Requested often, but with no implementation in the renderer yet. */
        val NOT_IMPLEMENTED = listOf("Lighting Quality", "Volumetric Effects", "Ambient Occlusion", "Depth of Field", "Motion Blur")

        /** Internal target of the renderer for a screen of [w] x [h] pixels: the 16:10 (or full) viewport times the scale. */
        fun internalSize(w: Int, h: Int, aspect16x10: Boolean, scale: Float): Pair<Int, Int> {
            var vw = maxOf(w, h); var vh = minOf(w, h)
            if (aspect16x10) { if (vw * 10 > vh * 16) vw = vh * 16 / 10 else vh = vw * 10 / 16 }
            return (vw * scale).roundToInt() to (vh * scale).roundToInt()
        }
    }
}
