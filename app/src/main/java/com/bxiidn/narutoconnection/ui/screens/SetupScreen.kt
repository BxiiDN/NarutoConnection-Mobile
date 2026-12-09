package com.bxiidn.narutoconnection.ui.screens

import android.content.Intent
import android.net.Uri
import android.provider.DocumentsContract
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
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
    Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(14.dp)) {
        ScreenTitle("Folder Game", "File sumber di NSConnection hanya dibaca. Hasil persiapan, konfigurasi, cache, save, dan mods disimpan terpisah di penyimpanan aplikasi.")
        Panel(title = "Izin folder") {
            val granted = prefs.gameTreeUri?.let { u -> ctx.contentResolver.persistedUriPermissions.any { it.uri.toString() == u && it.isReadPermission } } == true
            KeyValue("Folder", prefs.gameTreeUri?.let { Uri.decode(it).substringAfterLast("tree/") } ?: "Belum dipilih")
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                StatusPill(if (granted) "Izin baca tersimpan" else "Belum ada izin", if (granted) Level.OK else Level.BAD)
            }
            Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                NscButton("Pilih folder NSConnection", { picker.launch(Uri.parse(NSC_INITIAL)) }, primary = prefs.gameTreeUri == null)
                NscButton("Scan ulang", { state.startScan(false) }, enabled = prefs.gameTreeUri != null && p == null)
                NscButton("Scan penuh (hash semua data)", { state.startScan(true) }, enabled = prefs.gameTreeUri != null && p == null)
                if (p != null) NscButton("Batal", { state.cancelScan() })
            }
        }
        if (p != null) Panel(title = "Progres scan") {
            Progress(p.fraction, "${p.phase} — ${p.done}/${p.total}")
            Text(p.current, style = MaterialTheme.typography.bodyMedium, color = Nsc.TextDim, maxLines = 1)
            if (p.bytesTotal > 0) Text("${FileUtil.human(p.bytesDone)} / ${FileUtil.human(p.bytesTotal)}", color = Nsc.TextDim)
        }
        if (r != null) ReportPanels(r)
    }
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
