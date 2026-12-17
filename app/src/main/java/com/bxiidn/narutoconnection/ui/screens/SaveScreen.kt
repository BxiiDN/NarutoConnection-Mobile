package com.bxiidn.narutoconnection.ui.screens

import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.selection.selectable
import androidx.compose.material3.Icon
import androidx.compose.ui.draw.clip
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.style.TextOverflow
import com.bxiidn.narutoconnection.ui.components.ApplyBar
import com.bxiidn.narutoconnection.ui.components.NscIcons
import com.bxiidn.narutoconnection.ui.components.ScreenFrame
import com.bxiidn.narutoconnection.ui.components.SectionLabel
import com.bxiidn.narutoconnection.ui.components.ToggleRow
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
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
    var active by remember { mutableStateOf(prefs.activeSaveProfile) }
    var draft by remember { mutableStateOf(active) }
    var importing by remember { mutableStateOf(false) }
    var restoreFor by remember { mutableStateOf<SaveProfile?>(null) }
    var confirmDelete by remember { mutableStateOf<SaveProfile?>(null) }
    val date = remember { DateFormat.getDateInstance(DateFormat.MEDIUM) }
    fun activate(p: SaveProfile) { sm.setActive(p.name); active = p.name; draft = p.name; tick++; state.toast("Slot '${p.name}' dipakai.") }

    ScreenFrame(footer = {
        ApplyBar(draft != active, { draft = active }, { profiles.firstOrNull { it.name == draft }?.let { if (it.verified || it.files.isEmpty()) activate(it) else confirmActivate = it } }) {
            ToggleRow("Auto backup", autoBackup, Modifier.width(190.dp)) { autoBackup = it; prefs.autoBackupSaves = it }
            Text(if (draft != active) "Apply untuk memakai slot '$draft'" else "Slot aktif: $active", color = if (draft != active) Nsc.Chakra else Nsc.TextDim, style = MaterialTheme.typography.labelLarge)
        }
    }) {
        Text("Save Manager", style = MaterialTheme.typography.headlineMedium)
        Row(Modifier.fillMaxWidth().padding(top = 14.dp), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Text("Current Save Location", color = Nsc.TextDim, style = MaterialTheme.typography.bodyLarge)
            Row(Modifier.background(Nsc.Panel, RoundedCornerShape(7.dp)).border(1.dp, Nsc.Line, RoundedCornerShape(7.dp)).padding(horizontal = 12.dp, vertical = 8.dp), verticalAlignment = Alignment.CenterVertically) {
                Icon(NscIcons.Folder, null, Modifier.size(18.dp), tint = Nsc.TextDim); Spacer(Modifier.width(8.dp))
                Text("files/saves/$active", color = Nsc.TextDim)
            }
            Spacer(Modifier.weight(1f))
            NscButton("Import Save", { importName = "impor_" + System.currentTimeMillis() / 1000; importing = true }, icon = NscIcons.Import, height = 38.dp)
            NscButton("Export Save", { profiles.firstOrNull { it.name == draft }?.let { exportTarget = it; exporter.launch("nsc_save_${it.name}.zip") } }, icon = NscIcons.Export, height = 38.dp)
        }
        Column(Modifier.weight(1f).verticalScroll(rememberScrollState()).padding(top = 22.dp, bottom = 14.dp), verticalArrangement = Arrangement.spacedBy(11.dp)) {
            SectionLabel("SAVE SLOTS")
            Spacer(Modifier.height(3.dp))
            profiles.forEachIndexed { i, p ->
                val sel = p.name == draft
                SaveRow(sel, Modifier.selectable(sel, role = Role.RadioButton) { draft = p.name }) {
                    Text("Slot %02d - %s".format(i + 1, p.name), Modifier.weight(1.3f), style = MaterialTheme.typography.titleMedium, maxLines = 1, overflow = TextOverflow.Ellipsis)
                    VLine(); Text(if (p.files.isEmpty()) "Kosong" else FileUtil.human(p.files.sumOf { it.length() }), Modifier.weight(0.55f), color = Nsc.TextDim)
                    VLine(); Text(p.files.maxOfOrNull { it.lastModified() }?.let { date.format(Date(it)) } ?: "-", Modifier.weight(0.75f), color = Nsc.TextDim)
                    Box(Modifier.width(84.dp)) { if (p.name == active) StatusPill("Active", Level.OK) }
                    NscButton("Backup Save", { state.launch { val f = withContext(Dispatchers.IO) { sm.backup(p, "manual") }; tick++; state.toast(if (f == null) "Slot kosong, tidak ada yang dicadangkan." else "Cadangan dibuat.") } }, height = 37.dp)
                    NscButton("Restore Save", { restoreFor = p }, height = 37.dp, enabled = backups.isNotEmpty())
                    NscButton("Delete Save", { confirmDelete = p }, height = 37.dp, danger = true, enabled = p.files.isNotEmpty() || p.name != active)
                }
            }
            Spacer(Modifier.height(8.dp))
            SectionLabel("BACKUP HISTORY")
            Spacer(Modifier.height(3.dp))
            if (backups.isEmpty()) Text("Belum ada cadangan.", color = Nsc.TextDim)
            backups.forEach { b ->
                SaveRow(false) {
                    Text(b.name, Modifier.weight(1.3f), color = Nsc.Text.copy(alpha = 0.85f), maxLines = 1, overflow = TextOverflow.Ellipsis)
                    Text(FileUtil.human(b.length()), Modifier.weight(0.55f), color = Nsc.TextDim)
                    Text(date.format(Date(b.lastModified())), Modifier.weight(0.75f), color = Nsc.TextDim)
                }
            }
        }
    }
    if (importing) AlertDialog(
        onDismissRequest = { importing = false }, containerColor = Nsc.Panel, title = { Text("Import save PC") },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                Text("Lokasi di PC: <Steam>\\userdata\\<id>\\1020790\\remote\\. Salin isinya ke tablet, lalu pilih di sini.", style = MaterialTheme.typography.bodyMedium)
                Text("Format save belum terdokumentasi publik, jadi yang diperiksa hanya strukturnya. Hasil impor masuk ke slot baru dan tidak langsung aktif.", color = Nsc.Warn, style = MaterialTheme.typography.bodyMedium)
                OutlinedTextField(importName, { importName = it }, label = { Text("Nama slot") }, singleLine = true, modifier = Modifier.fillMaxWidth())
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    NscButton("Pilih file", { importing = false; pickFiles.launch(arrayOf("*/*")) }, primary = true)
                    NscButton("Pilih folder", { importing = false; pickFolder.launch(null) })
                }
            }
        },
        confirmButton = { TextButton({ importing = false }) { Text("Batal") } },
    )
    restoreFor?.let { p ->
        AlertDialog(
            onDismissRequest = { restoreFor = null }, containerColor = Nsc.Panel, title = { Text("Pulihkan ke slot '${p.name}'") },
            text = {
                Column(Modifier.verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Text("Isi slot saat ini dicadangkan dulu.", color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
                    // Backups of this slot first.
                    backups.sortedByDescending { it.name.startsWith(p.name + "_") }.forEach { b ->
                        NscButton(b.nameWithoutExtension, {
                            restoreFor = null
                            state.launch {
                                withContext(Dispatchers.IO) { sm.restore(b, p.name) }
                                    .onSuccess { state.toast("Dipulihkan ke '${it.name}'.") }.onFailure { state.toast("Gagal: ${it.message}") }
                                tick++
                            }
                        }, Modifier.fillMaxWidth(), height = 40.dp)
                    }
                }
            },
            confirmButton = { TextButton({ restoreFor = null }) { Text("Batal") } },
        )
    }
    confirmDelete?.let { p ->
        AlertDialog(
            onDismissRequest = { confirmDelete = null }, containerColor = Nsc.Panel, title = { Text("Hapus slot '${p.name}'?") },
            text = { Text("${p.files.size} file dihapus dari slot ini. Cadangannya dibuat dulu dan muncul di Backup History.") },
            confirmButton = { TextButton({ confirmDelete = null; state.launch {
                withContext(Dispatchers.IO) { sm.delete(p) }; active = prefs.activeSaveProfile; draft = active; tick++
            } }) { Text("Hapus", color = Nsc.Bad) } },
            dismissButton = { TextButton({ confirmDelete = null }) { Text("Batal") } },
        )
    }
    confirmActivate?.let { p ->
        AlertDialog(
            onDismissRequest = { confirmActivate = null },
            title = { Text("Aktifkan save yang belum terverifikasi?") },
            text = { Text("Format profil '${p.name}' belum dapat diverifikasi terhadap versi game. Save aktif saat ini akan dicadangkan dulu dan tidak ditimpa.") },
            confirmButton = { TextButton({
                sm.profiles().firstOrNull { it.name == prefs.activeSaveProfile }?.let { sm.backup(it, "sebelum_ganti_profil") }
                confirmActivate = null; activate(p)
            }) { Text("Aktifkan") } },
            dismissButton = { TextButton({ confirmActivate = null }) { Text("Batal") } },
            containerColor = Nsc.Panel,
        )
    }
}

@Composable
private fun SaveRow(selected: Boolean, modifier: Modifier = Modifier, content: @Composable RowScope.() -> Unit) {
    val sh = RoundedCornerShape(10.dp)
    Row(
        Modifier.fillMaxWidth().clip(sh).background(Nsc.Panel.copy(alpha = 0.9f), sh).border(if (selected) 1.5.dp else 1.dp, if (selected) Nsc.Orange.copy(alpha = 0.8f) else Nsc.Line, sh)
            .then(modifier).heightIn(min = 58.dp).padding(horizontal = 18.dp, vertical = 9.dp),
        verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp), content = content,
    )
}

@Composable
private fun VLine() = Box(Modifier.width(1.dp).height(26.dp).background(Nsc.Line))
