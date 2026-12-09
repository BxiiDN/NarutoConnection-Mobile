package com.bxiidn.narutoconnection.ui.screens

import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Image
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.scale
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.unit.dp
import com.bxiidn.narutoconnection.R
import com.bxiidn.narutoconnection.core.FileUtil
import com.bxiidn.narutoconnection.input.InputSource
import com.bxiidn.narutoconnection.ui.AppState
import com.bxiidn.narutoconnection.ui.Dest
import com.bxiidn.narutoconnection.ui.components.KeyValue
import com.bxiidn.narutoconnection.ui.components.Level
import com.bxiidn.narutoconnection.ui.components.NscButton
import com.bxiidn.narutoconnection.ui.components.Panel
import com.bxiidn.narutoconnection.ui.components.StatusPill
import com.bxiidn.narutoconnection.ui.theme.Nsc
import java.text.DateFormat
import java.util.Date

/** Readiness gate used by Main/Lanjutkan. Returns the list of reasons the game cannot start. */
fun startBlockers(state: AppState): List<String> {
    val r = state.report
    val out = ArrayList<String>()
    if (state.services.prefs.gameTreeUri == null) out += "Folder NSConnection belum dipilih dan diberi izin."
    if (r == null) { out += "Folder belum pernah di-scan."; return out }
    val b = r.optJSONArray("blockers")
    if (b != null) for (i in 0 until b.length()) out += b.getString(i)
    if (out.isEmpty()) out += "Host runtime game belum ada di build launcher ini; modul ARM64 tidak dapat dijalankan."
    return out
}

@Composable
fun HomeScreen(state: AppState) {
    val r = state.report
    val prefs = state.services.prefs
    val input by state.services.input.state.collectAsState()
    val pads by state.services.input.pads.collectAsState()
    var blockDialog by remember { mutableStateOf<Pair<String, List<String>>?>(null) }
    val t = rememberInfiniteTransition(label = "home")
    val mainFocus = remember { FocusRequester() }
    LaunchedEffect(pads.isNotEmpty()) { if (pads.isNotEmpty()) runCatching { mainFocus.requestFocus() } }
    val glow by t.animateFloat(0.97f, 1.03f, infiniteRepeatable(tween(2200), RepeatMode.Reverse), label = "glow")

    Row(Modifier.fillMaxSize(), horizontalArrangement = Arrangement.spacedBy(20.dp)) {
        Box(Modifier.fillMaxHeight().weight(0.42f), contentAlignment = Alignment.Center) {
            Image(
                painterResource(R.drawable.hero_art), contentDescription = "Ilustrasi",
                contentScale = ContentScale.Crop,
                modifier = Modifier.fillMaxWidth().aspectRatio(1f).scale(glow).clip(RoundedCornerShape(28.dp))
                    .border(2.dp, Nsc.Orange.copy(alpha = 0.6f), RoundedCornerShape(28.dp)),
            )
        }
        Column(
            Modifier.fillMaxHeight().weight(0.58f).verticalScroll(rememberScrollState()),
            verticalArrangement = Arrangement.spacedBy(14.dp),
        ) {
            Text("NARUTO X BORUTO", style = MaterialTheme.typography.titleLarge, color = Nsc.Orange)
            Text("Ultimate Ninja STORM CONNECTIONS", style = MaterialTheme.typography.headlineLarge, color = Nsc.Text)
            Text("Launcher port native Android ARM64 — Xiaomi Pad 6", style = MaterialTheme.typography.bodyLarge, color = Nsc.TextDim)
            Row(horizontalArrangement = Arrangement.spacedBy(14.dp)) {
                NscButton("MAIN", {
                    val b = startBlockers(state)
                    blockDialog = "Belum dapat memulai game" to b
                }, primary = true, height = 60.dp, modifier = Modifier.focusRequester(mainFocus).width(220.dp))
                NscButton("LANJUTKAN", {
                    val b = startBlockers(state).toMutableList()
                    b.add(0, "Profil save aktif: ${prefs.activeSaveProfile}")
                    blockDialog = "Belum dapat melanjutkan" to b
                }, height = 60.dp, modifier = Modifier.width(200.dp))
            }
            Panel(title = "Status game") {
                val ready = r?.optBoolean("ready") == true
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    StatusPill(if (prefs.gameTreeUri != null) "Izin folder" else "Folder belum dipilih", if (prefs.gameTreeUri != null) Level.OK else Level.BAD)
                    StatusPill(if (r?.has("exePath") == true) "NSUNSC.exe" else "Exe tidak ada", if (r?.has("exePath") == true) Level.OK else Level.BAD)
                    StatusPill("CPK ${r?.optInt("cpkValid") ?: 0}/${r?.optJSONArray("cpk")?.length() ?: 0}", if ((r?.optInt("cpkValid") ?: 0) > 0) Level.OK else Level.BAD)
                }
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    val arm = r?.optJSONObject("arm64Module")?.optBoolean("valid") == true
                    StatusPill(if (arm) "Modul ARM64 valid" else "Modul ARM64 tidak ada", if (arm) Level.OK else Level.BAD)
                    StatusPill(if (ready) "SIAP" else "BELUM SIAP", if (ready) Level.OK else Level.WARN)
                }
                if (r != null) {
                    KeyValue("Scan terakhir", DateFormat.getDateTimeInstance().format(Date(r.optLong("finishedAt"))))
                    KeyValue("File / ukuran", "${r.optInt("fileCount")} file • ${FileUtil.human(r.optLong("totalBytes"))}")
                    val pe = r.optJSONObject("pe")
                    KeyValue("Executable", "${pe?.optString("machineName") ?: "-"} • versi ${pe?.optString("fileVersion")?.ifEmpty { "-" } ?: "-"}")
                }
                NscButton("Buka Folder Game & Scan", { state.dest = Dest.SETUP })
            }
            Panel(title = "Sistem") {
                KeyValue("Driver Vulkan", if (prefs.selectedDriver == "system") "Bawaan Qualcomm" else prefs.selectedDriver)
                KeyValue("Input aktif", if (input.source == InputSource.GAMEPAD) "Gamepad" else "Sentuh")
                KeyValue("Gamepad tersambung", if (pads.isEmpty()) "Tidak ada" else pads.joinToString { it.name })
                KeyValue("Profil kontrol", prefs.activeControlProfile)
                KeyValue("Profil save", prefs.activeSaveProfile)
            }
            Spacer(Modifier.height(8.dp))
        }
    }

    blockDialog?.let { (title, items) ->
        AlertDialog(
            onDismissRequest = { blockDialog = null },
            confirmButton = { TextButton({ blockDialog = null }) { Text("Tutup") } },
            dismissButton = { TextButton({ blockDialog = null; state.dest = Dest.DIAGNOSTICS }) { Text("Diagnostik") } },
            title = { Text(title) },
            text = {
                Column(Modifier.verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                    items.forEach { Text("• $it", style = MaterialTheme.typography.bodyMedium) }
                    Spacer(Modifier.height(4.dp))
                    Text(
                        "Launcher tidak akan menyatakan game siap hanya karena executable ditemukan. Game baru dapat dimulai setelah modul ARM64 hasil rekompilasi statis tersedia dan tervalidasi.",
                        style = MaterialTheme.typography.bodyMedium, color = Nsc.TextDim,
                    )
                }
            },
            containerColor = Nsc.Panel,
        )
    }
}
