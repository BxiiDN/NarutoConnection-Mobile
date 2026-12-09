package com.bxiidn.narutoconnection.controls

import android.view.KeyEvent

/**
 * Battle actions of STORM CONNECTIONS. Defaults were cross-checked against published control
 * guides (see docs/CONTROLS.md for sources). They are NOT yet read from the game's own config;
 * `verified` marks actions confirmed by at least two independent guides.
 */
enum class GameAction(
    val label: String,
    val xbox: String,
    val keyboard: String,
    val defaultKey: Int,
    val verified: Boolean,
    val note: String = "",
) {
    ATTACK("Serangan Jarak Dekat", "B", "J", KeyEvent.KEYCODE_BUTTON_B, true),
    JUMP("Lompat", "A", "Space", KeyEvent.KEYCODE_BUTTON_A, true),
    NINJUTSU("Ninjutsu / Chakra (tahan = isi chakra)", "Y", "I", KeyEvent.KEYCODE_BUTTON_Y, true),
    SHURIKEN("Shuriken", "X", "L", KeyEvent.KEYCODE_BUTTON_X, true),
    SUPPORT_1("Support 1", "LB", "U", KeyEvent.KEYCODE_BUTTON_L1, true),
    SUPPORT_2("Support 2", "RB", "O", KeyEvent.KEYCODE_BUTTON_R1, true),
    SUBSTITUTION("Substitution Jutsu", "LT", "H", KeyEvent.KEYCODE_BUTTON_L2, true),
    GUARD("Guard", "RT", "K", KeyEvent.KEYCODE_BUTTON_R2, true),
    LEADER_LEFT("Ganti Leader (kiri)", "Stik kanan ←", "Q", KeyEvent.KEYCODE_UNKNOWN, true, "Pada gamepad memakai sumbu stik kanan."),
    LEADER_RIGHT("Ganti Leader (kanan)", "Stik kanan →", "E", KeyEvent.KEYCODE_UNKNOWN, true, "Pada gamepad memakai sumbu stik kanan."),
    ITEM_UP("Item Ninja (atas)", "D-pad ↑", "1", KeyEvent.KEYCODE_DPAD_UP, false, "Palet item; urutan arah belum dipastikan."),
    ITEM_RIGHT("Item Ninja (kanan)", "D-pad →", "2", KeyEvent.KEYCODE_DPAD_RIGHT, false, "Palet item; urutan arah belum dipastikan."),
    ITEM_DOWN("Item Ninja (bawah)", "D-pad ↓", "3", KeyEvent.KEYCODE_DPAD_DOWN, false, "Palet item; urutan arah belum dipastikan."),
    ITEM_LEFT("Item Ninja (kiri)", "D-pad ←", "4", KeyEvent.KEYCODE_DPAD_LEFT, false, "Palet item; urutan arah belum dipastikan."),
    AWAKENING("Awakening", "R3", "G", KeyEvent.KEYCODE_BUTTON_THUMBR, false, "Hanya satu sumber panduan."),
    PAUSE("Jeda / Menu", "Menu", "Esc", KeyEvent.KEYCODE_BUTTON_START, true);

    companion object {
        fun byName(n: String): GameAction? = entries.firstOrNull { it.name == n }
    }
}

/** Simultaneous-press shortcuts. Each is just a set of real actions pressed together. */
data class ComboDef(val id: String, val label: String, val actions: List<GameAction>, val source: String)

object Combos {
    val list = listOf(
        ComboDef("ULTIMATE", "Ultimate Jutsu (Ninjutsu + Serangan)", listOf(GameAction.NINJUTSU, GameAction.ATTACK),
            "Panduan kontrol (Y + B bersamaan). Perlu verifikasi di game."),
        ComboDef("COUNTER", "Counter (Guard + Shuriken)", listOf(GameAction.GUARD, GameAction.SHURIKEN),
            "Panduan kontrol PS (R2 + Square). Perlu verifikasi di game."),
        ComboDef("THROW", "Lempar (Guard + Ninjutsu)", listOf(GameAction.GUARD, GameAction.NINJUTSU),
            "Panduan kontrol PS (R2 + Triangle). Perlu verifikasi di game."),
    )
    fun byId(id: String) = list.firstOrNull { it.id == id }
}
