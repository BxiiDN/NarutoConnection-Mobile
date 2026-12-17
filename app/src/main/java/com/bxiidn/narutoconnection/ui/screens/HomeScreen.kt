package com.bxiidn.narutoconnection.ui.screens

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.bxiidn.narutoconnection.core.GraphicsDraft
import com.bxiidn.narutoconnection.driver.DriverManager
import com.bxiidn.narutoconnection.ui.AppState
import com.bxiidn.narutoconnection.ui.Dest
import com.bxiidn.narutoconnection.ui.components.BottomBar
import com.bxiidn.narutoconnection.ui.components.HeroArt
import com.bxiidn.narutoconnection.ui.components.NscButton
import com.bxiidn.narutoconnection.ui.components.NscIcons
import com.bxiidn.narutoconnection.ui.theme.Nsc

/** Readiness gate used by Play. Returns the list of reasons the game cannot start. */
fun startBlockers(state: AppState): List<String> {
    val r = state.report
    val out = ArrayList<String>()
    if (state.services.prefs.gameTreeUri == null) out += "Folder game belum dipilih dan diberi izin."
    if (r == null) { out += "Folder belum pernah di-scan."; return out }
    val b = r.optJSONArray("blockers")
    if (b != null) for (i in 0 until b.length()) out += b.getString(i)
    if (out.isEmpty()) out += "Host runtime game belum ada di build launcher ini; modul ARM64 tidak dapat dijalankan."
    return out
}

/** Short status for the pill above the title. It never says "ready" while [startBlockers] has an entry. */
private fun homeStatus(state: AppState): Pair<String, androidx.compose.ui.graphics.Color> = when {
    state.progress != null -> "SCANNING FILES" to Nsc.Chakra
    state.services.prefs.gameTreeUri == null && state.report == null -> "CHOOSE GAME FOLDER" to Nsc.Warn
    state.report == null -> "SCAN REQUIRED" to Nsc.Warn
    startBlockers(state).isEmpty() -> "READY TO PLAY" to Nsc.Orange
    (state.report?.optInt("cpkValid") ?: 0) > 0 -> "FILES OK · GAME NOT PLAYABLE YET" to Nsc.Warn
    else -> "NOT READY" to Nsc.Bad
}

/** Pixel size of the renderer's internal target on this screen, as text. */
@Composable
fun internalSizeText(d: GraphicsDraft, scale: Float = d.renderScale): String {
    val m = LocalContext.current.resources.displayMetrics
    val (w, h) = GraphicsDraft.internalSize(m.widthPixels, m.heightPixels, d.aspect16x10, scale)
    return "$w×$h"
}

@Composable
fun HomeScreen(state: AppState) {
    val prefs = state.services.prefs
    val pads by state.services.input.pads.collectAsState()
    var dialog by remember { mutableStateOf(false) }
    val playFocus = remember { FocusRequester() }
    LaunchedEffect(pads.isNotEmpty()) { if (pads.isNotEmpty()) runCatching { playFocus.requestFocus() } }
    val gfx = remember { GraphicsDraft.load(prefs) }
    val driver = remember { if (prefs.selectedDriver == DriverManager.SYSTEM) "System Default" else state.services.drivers.get(prefs.selectedDriver)?.name ?: prefs.selectedDriver }

    Column(Modifier.fillMaxSize()) {
        Box(Modifier.weight(1f).fillMaxWidth()) {
            HeroArt(state.services.paths.background, state.lookVersion, Modifier.align(Alignment.CenterEnd).fillMaxHeight().fillMaxWidth(0.58f))
            Column(Modifier.fillMaxHeight().padding(start = 48.dp), verticalArrangement = Arrangement.Center) {
                val (label, color) = homeStatus(state)
                Row(
                    Modifier.background(Nsc.Rail.copy(alpha = 0.95f), CircleShape).border(1.dp, Nsc.Line, CircleShape).padding(horizontal = 16.dp, vertical = 9.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    Box(Modifier.size(11.dp).background(color, CircleShape))
                    Spacer(Modifier.width(10.dp))
                    Text(label, color = Nsc.Text.copy(alpha = 0.85f), style = MaterialTheme.typography.labelLarge)
                }
                Spacer(Modifier.height(26.dp))
                Text("NARUTO X BORUTO", style = TextStyle(brush = Nsc.Fire, fontFamily = Nsc.Display, fontSize = 52.sp, lineHeight = 56.sp, fontWeight = FontWeight.Bold))
                Text("Ultimate Ninja STORM CONNECTIONS", color = Nsc.Text, style = MaterialTheme.typography.titleLarge.copy(fontSize = 27.sp, lineHeight = 34.sp))
                Spacer(Modifier.height(4.dp))
                Text("Launcher & port native ARM64, memakai file PC milik Anda", color = Nsc.TextDim, style = MaterialTheme.typography.bodyLarge)
                Spacer(Modifier.height(30.dp))
                Row(horizontalArrangement = Arrangement.spacedBy(18.dp), verticalAlignment = Alignment.CenterVertically) {
                    NscButton("PLAY NOW", { dialog = true }, Modifier.focusRequester(playFocus), primary = true, height = 54.dp, icon = NscIcons.Play)
                    NscButton("Settings", { state.dest = Dest.SETTINGS }, height = 52.dp)
                    NscButton("Game Files", { state.dest = Dest.FILES }, height = 52.dp)
                    NscButton("Save Manager", { state.dest = Dest.SAVES }, height = 52.dp)
                }
            }
        }
        val pe = state.report?.optJSONObject("pe")
        BottomBar(left = {
            BarItem("Game Version", pe?.optString("fileVersion")?.ifEmpty { null } ?: "belum di-scan")
            BarItem("Internal Resolution", internalSizeText(gfx))
            BarItem("Graphics Preset", gfx.presetName)
            BarItem("GPU Driver", driver)
        }, right = {})
    }

    if (dialog) PlayDialog(state) { dialog = false }
}

@Composable
private fun BarItem(k: String, v: String) = Row {
    Text("$k: ", color = Nsc.TextDim, style = MaterialTheme.typography.labelLarge)
    Text(v, color = Nsc.Text, style = MaterialTheme.typography.labelLarge, maxLines = 1)
}

/** Says why the game cannot start and offers what does run today. */
@Composable
private fun PlayDialog(state: AppState, close: () -> Unit) {
    val ctx = LocalContext.current
    val prefs = state.services.prefs
    fun run(mode: Int) {
        close()
        state.services.drivers.runtimeIntent(prefs.selectedDriver, mode)?.let { ctx.startActivity(it) } ?: state.toast("Driver terpilih tidak valid.")
    }
    AlertDialog(
        onDismissRequest = close, containerColor = Nsc.Panel, shape = RoundedCornerShape(14.dp),
        title = { Text("Game belum dapat dimainkan") },
        text = {
            Column(Modifier.verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                startBlockers(state).forEach { Text("• $it", style = MaterialTheme.typography.bodyMedium) }
                Text("Yang sudah berjalan di perangkat ini:", color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
                Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                    if (prefs.gameTreeUri != null) NscButton("Buka model & arena dari file game", { run(2) }, tint = true)
                    else NscButton("Pilih folder game", { close(); state.dest = Dest.FILES }, tint = true)
                    NscButton("Uji engine native", { run(prefs.runtimeMode) })
                }
            }
        },
        confirmButton = { TextButton(close) { Text("Tutup") } },
        dismissButton = { TextButton({ close(); state.openSettings(SettingsTab.DIAGNOSTICS) }) { Text("Diagnostik") } },
    )
}
