package com.bxiidn.narutoconnection.ui.screens

import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import com.bxiidn.narutoconnection.mods.Support
import com.bxiidn.narutoconnection.ui.AppState
import com.bxiidn.narutoconnection.ui.components.Level
import com.bxiidn.narutoconnection.ui.components.NscButton
import com.bxiidn.narutoconnection.ui.components.Panel
import com.bxiidn.narutoconnection.ui.components.ScreenTitle
import com.bxiidn.narutoconnection.ui.components.StatusPill
import com.bxiidn.narutoconnection.ui.theme.Nsc
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import org.json.JSONObject

@Composable
fun ModsScreen(state: AppState) {
    val mm = state.services.mods
    var tick by remember { mutableIntStateOf(0) }
    val importer = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) state.launch {
            withContext(Dispatchers.IO) { mm.import(uri) }
                .onSuccess { state.toast("Mod '${it.name}' diimpor (nonaktif). Dukungan: ${it.support.label}"); tick++ }
                .onFailure { state.toast("Impor gagal: ${it.message}") }
        }
    }
    val mods = remember(tick) { mm.list() }
    val conflicts = remember(tick) { mm.conflicts() }
    val overlayCount = remember(tick) {
        runCatching { JSONObject(java.io.File(state.services.paths.prepared, "vfs_overlay.json").readText()).getJSONObject("entries").length() }.getOrDefault(0)
    }
    Row(Modifier.fillMaxSize(), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
        Column(Modifier.weight(0.6f).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            ScreenTitle("Mods", "Paket .nsc/.ensc/.zip diekstrak ke penyimpanan aplikasi. File asli game tidak pernah diubah.")
            Panel(title = "Urutan pemuatan (atas dimuat dulu, bawah menang saat konflik)") {
                if (mods.isEmpty()) Text("Belum ada mod.", color = Nsc.TextDim)
                mods.forEach { m ->
                    Column(Modifier.fillMaxWidth().background(Nsc.PanelHi, RoundedCornerShape(10.dp)).padding(10.dp)) {
                        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            Switch(m.enabled, { on -> mm.setEnabled(m.id, on)?.let { state.toast(it) }; tick++ }, enabled = m.support.canEnable)
                            Column(Modifier.weight(1f)) {
                                Text("${m.order + 1}. ${m.name}", style = MaterialTheme.typography.titleMedium)
                                Text("oleh ${m.author} • v${m.version} • game: ${m.game} • ${m.files.size} file", color = Nsc.TextDim, style = MaterialTheme.typography.labelMedium)
                            }
                            NscButton("▲", { mm.move(m.id, -1); tick++ }, height = 38.dp)
                            NscButton("▼", { mm.move(m.id, 1); tick++ }, height = 38.dp)
                            NscButton("Hapus", { mm.remove(m.id); tick++ }, height = 38.dp)
                        }
                        Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                            m.kinds.forEach { StatusPill(it.label, Level.INFO) }
                            StatusPill(if (m.support == Support.OVERLAY_READY) "Overlay aset" else "Tidak didukung", if (m.support == Support.OVERLAY_READY) Level.OK else Level.BAD)
                        }
                        Text(m.support.label, color = if (m.support.canEnable) Nsc.TextDim else Nsc.Warn, style = MaterialTheme.typography.bodyMedium)
                        if (m.description.isNotEmpty()) Text(m.description, color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium, maxLines = 2)
                    }
                }
            }
        }
        Column(Modifier.weight(0.4f).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            Panel(title = "Impor") {
                NscButton("Impor paket mod", { importer.launch(arrayOf("*/*")) }, primary = true)
                Text("Didukung: penggantian aset (tekstur, audio, xfbin/cpk) lewat tabel overlay virtual. Mod karakter/stage/kostum yang butuh ModdingAPI dan mod kode DLL Windows dinonaktifkan karena tidak dapat berjalan di Android ARM64.", color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
            }
            Panel(title = "Konflik") {
                if (conflicts.isEmpty()) Text("Tidak ada konflik di antara mod aktif.", color = Nsc.Ok)
                conflicts.entries.take(20).forEach { (path, owners) ->
                    Text("$path ← ${owners.joinToString(" → ")} (menang: ${owners.last()})", style = MaterialTheme.typography.bodyMedium, color = Nsc.Warn)
                }
            }
            Panel(title = "Overlay & pemulihan") {
                Text("Entri overlay aktif: $overlayCount (prepared/vfs_overlay.json)", color = Nsc.TextDim)
                Text("Penerapan ke game menunggu runtime ARM64; file overlay sudah disusun untuk dibaca runtime.", color = Nsc.Warn, style = MaterialTheme.typography.bodyMedium)
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    NscButton("Mode aman (nonaktifkan semua)", { mm.disableAll(); tick++ })
                }
                val backups = remember(tick) { mm.stateBackups().take(5) }
                backups.forEach { b ->
                    Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.SpaceBetween) {
                        Text(b.nameWithoutExtension, style = MaterialTheme.typography.bodyMedium)
                        NscButton("Pulihkan", { runCatching { mm.restoreState(b) }.onFailure { state.toast("Gagal: ${it.message}") }; tick++ }, height = 38.dp)
                    }
                }
            }
        }
    }
}
