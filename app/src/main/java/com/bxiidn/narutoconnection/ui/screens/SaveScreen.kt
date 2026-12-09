package com.bxiidn.narutoconnection.ui.screens

import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import com.bxiidn.narutoconnection.core.FileUtil
import com.bxiidn.narutoconnection.saves.SaveProfile
import com.bxiidn.narutoconnection.ui.AppState
import com.bxiidn.narutoconnection.ui.components.Level
import com.bxiidn.narutoconnection.ui.components.NscButton
import com.bxiidn.narutoconnection.ui.components.Panel
import com.bxiidn.narutoconnection.ui.components.ScreenTitle
import com.bxiidn.narutoconnection.ui.components.StatusPill
import com.bxiidn.narutoconnection.ui.theme.Nsc
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import java.text.DateFormat
import java.util.Date

@Composable
fun SaveScreen(state: AppState) {
    val sm = state.services.saves
    val prefs = state.services.prefs
    val ctx = LocalContext.current
    var tick by remember { mutableIntStateOf(0) }
    var importName by remember { mutableStateOf("impor_" + System.currentTimeMillis() / 1000) }
    var confirmActivate by remember { mutableStateOf<SaveProfile?>(null) }
    var exportTarget by remember { mutableStateOf<SaveProfile?>(null) }
    var autoBackup by remember { mutableStateOf(prefs.autoBackupSaves) }

    val pickFiles = rememberLauncherForActivityResult(ActivityResultContracts.OpenMultipleDocuments()) { uris ->
        if (uris.isNotEmpty()) state.launch {
            val r = withContext(Dispatchers.IO) { sm.importFiles(uris, importName, "file PC/komunitas") }
            r.onSuccess { state.toast("Diimpor ke profil '${it.name}' (belum diaktifkan)."); tick++ }.onFailure { state.toast("Impor ditolak: ${it.message}") }
        }
    }
    val pickFolder = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocumentTree()) { uri ->
        if (uri != null) state.launch {
            val r = withContext(Dispatchers.IO) { sm.importFolder(uri, importName) }
            r.onSuccess { state.toast("Folder diimpor ke '${it.name}' (belum diaktifkan)."); tick++ }.onFailure { state.toast("Impor ditolak: ${it.message}") }
        }
    }
    val exporter = rememberLauncherForActivityResult(ActivityResultContracts.CreateDocument("application/zip")) { uri ->
        val p = exportTarget
        if (uri != null && p != null) state.launch {
            runCatching { withContext(Dispatchers.IO) { ctx.contentResolver.openOutputStream(uri)?.let { sm.export(p, it) } } }
                .onSuccess { state.toast("Profil diekspor.") }.onFailure { state.toast("Ekspor gagal: ${it.message}") }
        }
    }

    val profiles = remember(tick) { sm.profiles() }
    val backups = remember(tick) { sm.backups() }
    Row(Modifier.fillMaxSize(), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
        Column(Modifier.weight(0.58f).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            ScreenTitle("Save Game", "Data save game asli (bukan save state). Disimpan terpisah dari folder NSConnection.")
            Panel(title = "Profil save") {
                profiles.forEach { p ->
                    val active = p.name == prefs.activeSaveProfile
                    Column(Modifier.fillMaxWidth().background(if (active) Nsc.Orange.copy(alpha = 0.10f) else Nsc.PanelHi, RoundedCornerShape(10.dp)).padding(10.dp)) {
                        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            Text(p.name, style = MaterialTheme.typography.titleMedium)
                            if (active) StatusPill("Aktif", Level.OK)
                            StatusPill(if (p.verified) "Format terverifikasi" else "Format belum terverifikasi", if (p.verified) Level.OK else Level.WARN)
                        }
                        Text("${p.files.size} file • ${FileUtil.human(p.files.sumOf { it.length() })} • sumber: ${p.meta.optString("source", "-")}", color = Nsc.TextDim)
                        val compat = p.meta.optJSONObject("compat")
                        if (compat != null) Text("Kompatibilitas: ${compat.optString("status")} ${compat.optString("detail")}", color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
                        val files = p.meta.optJSONArray("files")
                        if (files != null) for (i in 0 until minOf(files.length(), 6)) {
                            val f = files.getJSONObject(i)
                            Text("  ${f.optString("name")} — ${f.optLong("size")} B, magic ${f.optString("magic")}, entropi ${f.optString("entropyHint")}", style = MaterialTheme.typography.labelMedium, color = Nsc.TextDim)
                        }
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            if (!active) NscButton("Aktifkan", { if (p.verified) { sm.setActive(p.name); tick++ } else confirmActivate = p }, height = 40.dp)
                            NscButton("Cadangkan", { state.launch { withContext(Dispatchers.IO) { sm.backup(p, "manual") }; tick++; state.toast("Cadangan dibuat.") } }, height = 40.dp)
                            NscButton("Ekspor", { exportTarget = p; exporter.launch("nsc_save_${p.name}.zip") }, height = 40.dp)
                            if (!active) NscButton("Hapus", { state.launch { withContext(Dispatchers.IO) { sm.delete(p) }; tick++ } }, height = 40.dp)
                        }
                    }
                }
            }
        }
        Column(Modifier.weight(0.42f).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            Panel(title = "Impor save PC / komunitas") {
                Text("Lokasi save Steam di PC: <Steam>\\userdata\\<id>\\1020790\\remote\\. Salin isi folder itu ke tablet lalu impor.", color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
                Text("Format internal save belum terdokumentasi publik, jadi impor hanya memeriksa struktur (tipe file, ukuran, hash, entropi) dan masuk ke profil BARU yang tidak langsung aktif.", color = Nsc.Warn, style = MaterialTheme.typography.bodyMedium)
                OutlinedTextField(importName, { importName = it }, label = { Text("Nama profil tujuan") }, singleLine = true, modifier = Modifier.fillMaxWidth())
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    NscButton("Pilih file", { pickFiles.launch(arrayOf("*/*")) }, primary = true)
                    NscButton("Pilih folder 'remote'", { pickFolder.launch(null) })
                }
            }
            Panel(title = "Cadangan otomatis") {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Switch(autoBackup, { autoBackup = it; prefs.autoBackupSaves = it })
                    Spacer(Modifier.width(8.dp)); Text("Cadangkan sebelum impor, restore, dan hapus")
                }
                Text("Cadangan tetap dibuat sebelum operasi yang menimpa save aktif, apa pun pilihan ini.", color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
                if (backups.isEmpty()) Text("Belum ada cadangan.", color = Nsc.TextDim)
                backups.take(12).forEach { b ->
                    Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.SpaceBetween) {
                        Column(Modifier.weight(1f)) {
                            Text(b.nameWithoutExtension, style = MaterialTheme.typography.bodyMedium)
                            Text("${DateFormat.getDateTimeInstance().format(Date(b.lastModified()))} • ${FileUtil.human(b.length())}", color = Nsc.TextDim, style = MaterialTheme.typography.labelMedium)
                        }
                        NscButton("Pulihkan", {
                            state.launch {
                                withContext(Dispatchers.IO) { sm.restore(b, prefs.activeSaveProfile) }
                                    .onSuccess { state.toast("Dipulihkan ke '${it.name}' (save sebelumnya dicadangkan dulu).") }
                                    .onFailure { state.toast("Gagal: ${it.message}") }
                                tick++
                            }
                        }, height = 40.dp)
                    }
                }
            }
        }
    }
    confirmActivate?.let { p ->
        AlertDialog(
            onDismissRequest = { confirmActivate = null },
            title = { Text("Aktifkan save yang belum terverifikasi?") },
            text = { Text("Format profil '${p.name}' belum dapat diverifikasi terhadap versi game. Save aktif saat ini akan dicadangkan dulu dan tidak ditimpa.") },
            confirmButton = { TextButton({
                sm.profiles().firstOrNull { it.name == prefs.activeSaveProfile }?.let { sm.backup(it, "sebelum_ganti_profil") }
                sm.setActive(p.name); confirmActivate = null; tick++
            }) { Text("Aktifkan") } },
            dismissButton = { TextButton({ confirmActivate = null }) { Text("Batal") } },
            containerColor = Nsc.Panel,
        )
    }
}
