package com.bxiidn.narutoconnection.controls

import org.json.JSONArray
import org.json.JSONObject
import java.io.File

enum class ElementKind { STICK, BUTTON, COMBO, DPAD }

data class ControlElement(
    val id: String,
    val kind: ElementKind,
    /** GameAction name for BUTTON, combo id for COMBO, "MOVE" for STICK, "ITEM" for DPAD. */
    val mapping: String,
    val x: Float,              // centre, fraction of width (0..1)
    val y: Float,              // centre, fraction of height (0..1)
    val sizeDp: Float,
    val opacity: Float = 0.55f,
    val hitboxScale: Float = 1.15f,   // touch area relative to the drawn size
    val sensitivity: Float = 1.0f,    // stick only
    val deadzone: Float = 0.12f,      // stick only (0..0.5)
    val visible: Boolean = true,
) {
    fun toJson(): JSONObject = JSONObject()
        .put("id", id).put("kind", kind.name).put("mapping", mapping).put("x", x.toDouble()).put("y", y.toDouble())
        .put("sizeDp", sizeDp.toDouble()).put("opacity", opacity.toDouble()).put("hitboxScale", hitboxScale.toDouble())
        .put("sensitivity", sensitivity.toDouble()).put("deadzone", deadzone.toDouble()).put("visible", visible)

    val label: String
        get() = when (kind) {
            ElementKind.STICK -> "Analog"
            ElementKind.DPAD -> "Item"
            ElementKind.COMBO -> Combos.byId(mapping)?.label?.substringBefore(" (") ?: mapping
            ElementKind.BUTTON -> shortLabel(GameAction.byName(mapping))
        }

    companion object {
        fun fromJson(o: JSONObject) = ControlElement(
            o.getString("id"), ElementKind.valueOf(o.getString("kind")), o.getString("mapping"),
            o.getDouble("x").toFloat().coerceIn(0f, 1f), o.getDouble("y").toFloat().coerceIn(0f, 1f),
            o.getDouble("sizeDp").toFloat().coerceIn(28f, 260f), o.optDouble("opacity", 0.55).toFloat().coerceIn(0.05f, 1f),
            o.optDouble("hitboxScale", 1.15).toFloat().coerceIn(0.8f, 2f), o.optDouble("sensitivity", 1.0).toFloat().coerceIn(0.3f, 3f),
            o.optDouble("deadzone", 0.12).toFloat().coerceIn(0f, 0.5f), o.optBoolean("visible", true),
        )

        fun shortLabel(a: GameAction?): String = when (a) {
            GameAction.ATTACK -> "Attack"
            GameAction.JUMP -> "Jump"
            GameAction.NINJUTSU -> "Chakra"
            GameAction.SHURIKEN -> "Kunai"
            GameAction.SUPPORT_1 -> "Support 1"
            GameAction.SUPPORT_2 -> "Support 2"
            GameAction.SUBSTITUTION -> "Subst."
            GameAction.GUARD -> "Guard"
            GameAction.LEADER_LEFT -> "◀ Leader"
            GameAction.LEADER_RIGHT -> "Leader ▶"
            GameAction.AWAKENING -> "Awakening"
            GameAction.PAUSE -> "II"
            GameAction.ITEM_UP, GameAction.ITEM_DOWN, GameAction.ITEM_LEFT, GameAction.ITEM_RIGHT -> "Item"
            null -> "?"
        }
    }
}

data class ControlLayout(val name: String, val elements: List<ControlElement>, val version: Int = 1) {
    fun toJson(): JSONObject = JSONObject().put("format", "nsc-touch-layout").put("version", version).put("name", name)
        .put("elements", JSONArray(elements.map { it.toJson() }))

    companion object {
        fun fromJson(o: JSONObject): ControlLayout {
            require(o.optString("format") == "nsc-touch-layout") { "Bukan file layout NarutoConnection." }
            val arr = o.getJSONArray("elements")
            val els = (0 until arr.length()).map { ControlElement.fromJson(arr.getJSONObject(it)) }
            for (e in els) {
                when (e.kind) {
                    ElementKind.BUTTON -> require(GameAction.byName(e.mapping) != null) { "Aksi tidak dikenal: ${e.mapping}" }
                    ElementKind.COMBO -> require(Combos.byId(e.mapping) != null) { "Kombinasi tidak dikenal: ${e.mapping}" }
                    else -> {}
                }
            }
            return ControlLayout(o.optString("name", "Impor"), els, o.optInt("version", 1))
        }

        /**
         * Default for a 16:10 landscape tablet. The top 20 % stays free for the health/chakra/storm
         * gauges and timer; buttons are arranged in thumb arcs at the lower corners.
         */
        fun default16x10(): ControlLayout = ControlLayout(
            "Bawaan 16:10",
            listOf(
                ControlElement("stick", ElementKind.STICK, "MOVE", 0.165f, 0.70f, 200f, 0.65f, 1.3f),
                ControlElement("sup1", ElementKind.BUTTON, GameAction.SUPPORT_1.name, 0.075f, 0.285f, 76f, 0.65f),
                ControlElement("sup2", ElementKind.BUTTON, GameAction.SUPPORT_2.name, 0.165f, 0.285f, 76f, 0.65f),
                ControlElement("leaderL", ElementKind.BUTTON, GameAction.LEADER_LEFT.name, 0.04f, 0.45f, 50f, 0.55f),
                ControlElement("leaderR", ElementKind.BUTTON, GameAction.LEADER_RIGHT.name, 0.29f, 0.45f, 50f, 0.55f),
                ControlElement("awaken", ElementKind.BUTTON, GameAction.AWAKENING.name, 0.90f, 0.285f, 78f, 0.65f),
                ControlElement("attack", ElementKind.BUTTON, GameAction.ATTACK.name, 0.82f, 0.69f, 112f, 0.65f),
                ControlElement("jump", ElementKind.BUTTON, GameAction.JUMP.name, 0.915f, 0.53f, 82f, 0.65f),
                ControlElement("ninjutsu", ElementKind.BUTTON, GameAction.NINJUTSU.name, 0.715f, 0.59f, 82f, 0.65f),
                ControlElement("guard", ElementKind.BUTTON, GameAction.GUARD.name, 0.735f, 0.85f, 82f, 0.65f),
                ControlElement("shuriken", ElementKind.BUTTON, GameAction.SHURIKEN.name, 0.915f, 0.85f, 82f, 0.65f),
                ControlElement("subst", ElementKind.BUTTON, GameAction.SUBSTITUTION.name, 0.645f, 0.755f, 64f, 0.60f),
                ControlElement("ultimate", ElementKind.COMBO, "ULTIMATE", 0.81f, 0.45f, 62f, 0.60f),
                ControlElement("items", ElementKind.DPAD, "ITEM", 0.36f, 0.85f, 104f, 0.55f),
                ControlElement("pause", ElementKind.BUTTON, GameAction.PAUSE.name, 0.5f, 0.94f, 42f, 0.5f),
            ),
        )
    }
}

/** Profile storage: config/controls/<name>.json. */
class ControlProfiles(private val dir: File) {
    fun names(): List<String> = (dir.listFiles { f -> f.extension == "json" }?.map { it.nameWithoutExtension } ?: emptyList())
        .let { if ("default" in it) it else listOf("default") + it }.sorted()

    fun load(name: String): ControlLayout {
        val f = File(dir, "$name.json")
        return if (f.isFile) runCatching { ControlLayout.fromJson(JSONObject(f.readText())) }.getOrElse { ControlLayout.default16x10() }
        else ControlLayout.default16x10()
    }

    fun save(name: String, layout: ControlLayout) {
        File(dir, "${sanitize(name)}.json").writeText(layout.toJson().toString(2))
    }

    fun delete(name: String) { if (name != "default") File(dir, "$name.json").delete() }

    fun reset(name: String) = save(name, ControlLayout.default16x10())

    companion object {
        fun sanitize(n: String) = n.trim().replace(Regex("[^A-Za-z0-9 _-]"), "_").ifEmpty { "profil" }.take(40)
    }
}
