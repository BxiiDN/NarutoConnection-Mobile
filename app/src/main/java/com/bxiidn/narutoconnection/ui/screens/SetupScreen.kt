package com.bxiidn.narutoconnection.ui.screens

import android.content.Intent
import android.net.Uri
import android.os.StatFs
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.TextButton
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.sp
import com.bxiidn.narutoconnection.ui.components.BottomBar
import com.bxiidn.narutoconnection.ui.components.NscIcons
import com.bxiidn.narutoconnection.ui.components.ScreenFrame
import com.bxiidn.narutoconnection.ui.components.UsageBar
import java.text.DateFormat
import java.util.Date
import android.provider.DocumentsContract
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import com.bxiidn.narutoconnection.core.AppLog
import com.bxiidn.narutoconnection.core.FileUtil
import com.bxiidn.narutoconnection.ui.AppState
import com.bxiidn.narutoconnection.ui.components.KeyValue
import com.bxiidn.narutoconnection.ui.components.Level
import com.bxiidn.narutoconnection.ui.components.NscButton
import com.bxiidn.narutoconnection.ui.components.Panel
import com.bxiidn.narutoconnection.ui.components.Progress
import com.bxiidn.narutoconnection.ui.components.ScreenTitle
import com.bxiidn.narutoconnection.ui.components.StatusPill
import com.bxiidn.narutoconnection.ui.theme.Nsc
import org.json.JSONObject

private const val NSC_INITIAL = "content://com.android.externalstorage.documents/document/primary%3ANSConnection"

@Composable
fun SetupScreen(state: AppState) {
    val ctx = LocalContext.current
    val prefs = state.services.prefs
    val picker = rememberLauncherForActivityResult(object : ActivityResultContracts.OpenDocumentTree() {
        override fun createIntent(context: android.content.Context, input: Uri?): Intent =
            super.createIntent(context, input).apply { putExtra(DocumentsContract.EXTRA_INITIAL_URI, Uri.parse(NSC_INITIAL)) }
    }) { uri ->
        if (uri != null) {
            try {
                ctx.contentResolver.takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION)
                prefs.gameTreeUri = uri.toString()
                val name = DocumentsContract.getTreeDocumentId(uri)
                AppLog.i("Setup", "folder granted: $name")
                if (!name.endsWith("NSConnection", ignoreCase = true))
                    state.toast("Folder dipilih: $name. Lokasi yang disarankan: /storage/emulated/0/NSConnection")
                state.startScan(false)
            } catch (t: Throwable) {
                state.toast("Izin folder gagal disimpan: ${t.message}")
            }
        }
    }
    val r = state.report
    val p = state.progress
    var details by remember { mutableStateOf(false) }
    var listing by remember { mutableStateOf(false) }
    val granted = remember(prefs.gameTreeUri, r) { prefs.gameTreeUri?.let { u -> ctx.contentResolver.persistedUriPermissions.any { it.uri.toString() == u && it.isReadPermission } } == true }
    val canScan = prefs.gameTreeUri != null && p == null
    ScreenFrame(footer = {
        BottomBar(left = {
            Text(
                if (r == null) "Belum pernah di-scan" else "Scan terakhir: " + DateFormat.getDateTimeInstance(DateFormat.MEDIUM, DateFormat.SHORT).format(Date(r.optLong("finishedAt"))),
                color = Nsc.TextDim, style = MaterialTheme.typography.labelLarge,
            )
        }, right = { if (r != null) NscButton(if (details) "Hide Details" else "Show Details", { details = !details }, height = 42.dp) })
    }) {
        ScreenTitle("Game Files")
        Column(Modifier.weight(1f).verticalScroll(rememberScrollState()).padding(top = 18.dp, bottom = 18.dp), verticalArrangement = Arrangement.spacedBy(16.dp)) {
            PathCard("Game Installation Directory", prefs.gameTreeUri?.let(::treePath) ?: "Belum dipilih",
                if (prefs.gameTreeUri != null && !granted) "Izin baca hilang. Pilih ulang foldernya." else null) {
                NscButton(if (prefs.gameTreeUri == null) "Choose Directory" else "Change Directory", { picker.launch(Uri.parse(NSC_INITIAL)) }, tint = true, enabled = p == null)
            }
            PathCard("Game Executable", r?.optString("exePath")?.ifEmpty { null } ?: if (r == null) "Belum di-scan" else "NSUNSC.exe tidak ditemukan", null) {
                NscButton("Browse Game Files", { listing = true }, enabled = r != null)
            }
            Panel(highlight = true) {
                Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                    Text("Game Data Status", Modifier.weight(1f), style = MaterialTheme.typography.titleLarge)
                    val (t, l) = dataStatus(r)
                    if (p != null) StatusPill("Scanning", Level.INFO) else StatusPill(t, l)
                }
                if (p != null) {
                    Progress(p.fraction, "${p.phase} — ${p.done}/${p.total}")
                    Text(p.current, style = MaterialTheme.typography.bodyMedium, color = Nsc.TextDim, maxLines = 1)
                    if (p.bytesTotal > 0) Text("${FileUtil.human(p.bytesDone)} / ${FileUtil.human(p.bytesTotal)}", color = Nsc.TextDim)
                    NscButton("Cancel", { state.cancelScan() })
                } else {
                    val disk = remember { runCatching { StatFs(android.os.Environment.getDataDirectory().path).totalBytes }.getOrDefault(0L) }
                    val bytes = r?.optLong("totalBytes") ?: 0L
                    Row(Modifier.fillMaxWidth().padding(top = 4.dp)) {
                        Text("Storage Usage", Modifier.weight(1f), color = Nsc.TextDim, style = MaterialTheme.typography.bodyLarge)
                        Text(if (r == null) "-" else FileUtil.human(bytes), style = MaterialTheme.typography.titleMedium)
                        Text(" / ${FileUtil.human(disk)}", color = Nsc.TextDim, style = MaterialTheme.typography.titleMedium)
                    }
                    UsageBar(if (disk > 0) (bytes.toDouble() / disk).toFloat() else 0f)
                    Row(
                        Modifier.fillMaxWidth().padding(top = 8.dp).background(androidx.compose.ui.graphics.Color.White.copy(alpha = 0.08f), RoundedCornerShape(8.dp)).padding(horizontal = 16.dp, vertical = 12.dp),
                        horizontalArrangement = Arrangement.spacedBy(26.dp),
                    ) {
                        Text("File Information", Modifier.weight(1f), color = Nsc.TextDim)
                        Fact("Files", r?.optInt("fileCount")?.toString() ?: "-")
                        Fact("Archives", if (r == null) "-" else "${r.optInt("cpkValid")}/${r.optJSONArray("cpk")?.length() ?: 0} valid")
                        Fact("Entries", r?.optLong("cpkEntriesTotal")?.toString() ?: "-")
                        Fact("ARM64 Module", if (r?.optJSONObject("arm64Module")?.optBoolean("valid") == true) "Valid" else "Belum ada")
                    }
                    Row(Modifier.padding(top = 8.dp), horizontalArrangement = Arrangement.spacedBy(16.dp)) {
                        NscButton("Verify Files", { state.startScan(false) }, primary = true, enabled = canScan, icon = NscIcons.Check, height = 46.dp)
                        NscButton("Deep Verify (SHA-256)", { state.startScan(true) }, enabled = canScan, height = 46.dp)
                    }
                    Text("Folder game hanya dibaca dan tidak pernah diubah. Bila ada file rusak, perbaiki lewat Steam di PC lalu salin ulang.",
                        color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
                }
            }
            if (details && r != null) ReportPanels(r)
        }
    }
    if (listing && r != null) FileListDialog(r) { listing = false }
}

/** "primary:NSConnection" tree URI -> a readable path. */
fun treePath(uri: String): String {
    val id = Uri.decode(uri).substringAfterLast("tree/")
    return if (id.startsWith("primary:")) "/storage/emulated/0/" + id.removePrefix("primary:") else "/storage/" + id.replaceFirst(":", "/")
}

/** State of the files only. Whether the game can run is a separate question (see Home). */
private fun dataStatus(r: JSONObject?): Pair<String, Level> {
    if (r == null) return "Not scanned" to Level.WARN
    val total = r.optJSONArray("cpk")?.length() ?: 0
    val ok = r.optInt("cpkValid")
    val exe = r.optJSONObject("pe")?.optBoolean("valid") == true
    return when {
        exe && total > 0 && ok == total -> "Files verified" to Level.OK
        ok > 0 || exe -> "Incomplete" to Level.WARN
        else -> "Not found" to Level.BAD
    }
}

@Composable
private fun PathCard(label: String, value: String, warning: String?, action: @Composable () -> Unit) {
    Panel {
        Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
            Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                Text(label, color = Nsc.TextDim, style = MaterialTheme.typography.bodyLarge)
                Text(value, style = MaterialTheme.typography.bodyLarge.copy(fontFamily = FontFamily.Monospace), maxLines = 1, overflow = TextOverflow.Ellipsis)
                if (warning != null) Text(warning, color = Nsc.Warn, style = MaterialTheme.typography.bodyMedium)
            }
            action()
        }
    }
}

@Composable
private fun Fact(k: String, v: String) = Row {
    Text("$k: ", color = Nsc.TextDim)
    Text(v, style = MaterialTheme.typography.titleMedium.copy(fontSize = 15.sp))
}

/** Read-only list of what the last scan found. */
@Composable
private fun FileListDialog(r: JSONObject, close: () -> Unit) {
    AlertDialog(
        onDismissRequest = close, containerColor = Nsc.Panel, confirmButton = { TextButton(close) { Text("Tutup") } },
        title = { Text("File game yang ditemukan") },
        text = {
            Column(Modifier.verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                for (key in listOf("executables", "dlls", "cpk")) {
                    val a = r.optJSONArray(key) ?: continue
                    for (i in 0 until a.length()) a.getJSONObject(i).let { o ->
                        Row { Text(o.optString("path"), Modifier.weight(1f), style = MaterialTheme.typography.bodyMedium, maxLines = 1, overflow = TextOverflow.Ellipsis)
                            Text(FileUtil.human(o.optLong("size")), color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium) }
                    }
                }
            }
        },
    )
}

@Composable
fun ReportPanels(r: JSONObject) {
    Panel(title = "Kesiapan") {
        StatusPill(if (r.optBoolean("ready")) "SIAP" else "BELUM SIAP", if (r.optBoolean("ready")) Level.OK else Level.BAD)
        val b = r.optJSONArray("blockers")
        if (b != null) for (i in 0 until b.length()) Text("✖ ${b.getString(i)}", color = Nsc.Bad, style = MaterialTheme.typography.bodyMedium)
        val w = r.optJSONArray("warnings")
        if (w != null) for (i in 0 until w.length()) Text("⚠ ${w.getString(i)}", color = Nsc.Warn, style = MaterialTheme.typography.bodyMedium)
        val m = r.optJSONArray("missingEssentials")
        if (m != null && m.length() > 0) Text("File inti yang kurang: " + (0 until m.length()).joinToString { m.getString(it) }, color = Nsc.Warn)
        Text(r.optString("referenceManifest"), color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
    }
    Panel(title = "Executable") {
        val pe = r.optJSONObject("pe")
        KeyValue("Path", r.optString("exePath", "-"))
        KeyValue("Ukuran", FileUtil.human(r.optLong("exeSize")))
        KeyValue("SHA-256", r.optString("exeSha256", "-").take(32) + "…")
        KeyValue("Build dikenal", r.optString("knownBuild", "-"))
        if (pe != null && pe.optBoolean("valid")) {
            KeyValue("Arsitektur", "${pe.optString("machineName")} (${pe.optString("format")})")
            KeyValue("Versi file/produk", "${pe.optString("fileVersion").ifEmpty { "-" }} / ${pe.optString("productVersion").ifEmpty { "-" }}")
            val vs = pe.optJSONObject("versionStrings")
            if (vs != null) vs.keys().forEach { k -> KeyValue(k, vs.optString(k)) }
            val secs = pe.optJSONArray("sections")
            if (secs != null) KeyValue("Section", (0 until secs.length()).joinToString { val s = secs.getJSONObject(it); "${s.optString("name")}(H=${"%.2f".format(s.optDouble("entropy"))})" })
            val imps = pe.optJSONArray("imports")
            if (imps != null) KeyValue("Impor DLL", (0 until imps.length()).joinToString { imps.getJSONObject(it).optString("dll") })
            val f = pe.optJSONArray("findings")
            if (f != null) for (i in 0 until f.length()) Text("• ${f.getString(i)}", style = MaterialTheme.typography.bodyMedium)
        } else if (pe != null) Text(pe.optString("error"), color = Nsc.Bad)
        val mk = r.optJSONObject("exeMarkers")
        if (mk != null) {
            val hits = mk.keys().asSequence().filter { mk.optInt(it) > 0 }.map { "$it×${mk.optInt(it)}" }.toList()
            KeyValue("Penanda string", if (hits.isEmpty()) "tidak ada (kemungkinan terenkripsi)" else hits.joinToString())
        }
    }
    Panel(title = "Arsip data (CPK) — dibaca oleh kode native ARM64") {
        KeyValue("CPK valid", "${r.optInt("cpkValid")} dari ${r.optJSONArray("cpk")?.length() ?: 0}")
        KeyValue("Total entri", r.optLong("cpkEntriesTotal").toString())
        val arr = r.optJSONArray("cpk")
        if (arr != null) for (i in 0 until minOf(arr.length(), 12)) {
            val c = arr.getJSONObject(i)
            Text(
                "${if (c.optBoolean("valid")) "✔" else "✖"} ${c.optString("path")} — ${FileUtil.human(c.optLong("size"))}, ${c.optLong("entries")} entri" +
                    (if (c.optLong("compressedEntries") > 0) ", ${c.optLong("compressedEntries")} terkompresi" else "") +
                    (if (c.optBoolean("tocMasked")) ", TOC ter-mask" else "") +
                    (if (!c.optBoolean("valid")) " — ${c.optString("error")}" else ""),
                style = MaterialTheme.typography.bodyMedium, color = if (c.optBoolean("valid")) Nsc.Text else Nsc.Bad,
            )
        }
    }
    Panel(title = "Uji pemuatan aset (sampel)") {
        val arr = r.optJSONArray("assetProbe")
        if (arr == null || arr.length() == 0) Text("Belum ada.", color = Nsc.TextDim)
        else for (i in 0 until arr.length()) {
            val a = arr.getJSONObject(i)
            Text(a.optString("path"), color = Nsc.Chakra, style = MaterialTheme.typography.labelLarge)
            val per = a.optJSONObject("perExtension")
            per?.keys()?.forEach { ext ->
                val m = per.getJSONObject(ext).optJSONObject("magic")
                Text("  $ext → " + (m?.keys()?.asSequence()?.joinToString { "$it×${m.optInt(it)}" } ?: "-"), style = MaterialTheme.typography.bodyMedium)
            }
            val us = a.optJSONArray("unknownSamples")
            if (us != null) for (k in 0 until us.length()) {
                val u = us.getJSONObject(k)
                Text("  ? ${u.optString("path")} — awal: ${u.optString("head16")} • entropi ${"%.2f".format(u.optDouble("entropy4k"))}", style = MaterialTheme.typography.labelMedium, color = Nsc.Warn)
            }
            val ct = a.optJSONObject("xfbinChunkTypes")
            if (ct != null && ct.length() > 0) Text("  Tipe chunk XFBIN: " + ct.keys().asSequence().joinToString(), style = MaterialTheme.typography.bodyMedium, color = Nsc.TextDim)
        }
    }
    Panel(title = "Modul ARM64") {
        val a = r.optJSONObject("arm64Module")
        KeyValue("Status", if (a?.optBoolean("valid") == true) "Valid" else "Tidak tersedia")
        Text(a?.optString("reason") ?: "-", style = MaterialTheme.typography.bodyMedium)
        KeyValue("Lokasi yang diharapkan", a?.optString("expectedPath") ?: "-")
        val abi = r.optJSONObject("nativeAbi")
        KeyValue("Kode audit berjalan sebagai", abi?.optString("abi") ?: "-")
    }
    Column(Modifier.fillMaxWidth()) {}
}
