package com.bxiidn.narutoconnection.ui.screens

import android.content.Intent
import android.net.Uri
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
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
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
import com.bxiidn.narutoconnection.driver.DriverManager
import com.bxiidn.narutoconnection.driver.TurnipCandidates
import com.bxiidn.narutoconnection.ui.AppState
import com.bxiidn.narutoconnection.ui.components.KeyValue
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
fun DriverScreen(state: AppState) {
    val dm = state.services.drivers
    val prefs = state.services.prefs
    val ctx = LocalContext.current
    var tick by remember { mutableIntStateOf(0) }
    var busy by remember { mutableStateOf<String?>(null) }
    val importer = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) state.launch {
            withContext(Dispatchers.IO) { dm.import(uri) }
                .onSuccess { state.toast(if (it.valid) "Driver '${it.name}' diimpor. Jalankan uji sebelum memilih." else "Driver diimpor tetapi gagal validasi."); tick++ }
                .onFailure { state.toast("Impor gagal: ${it.message}") }
        }
    }
    fun runTest(id: String) {
        if (busy != null) return
        state.launch {
            busy = "Menguji $id…"
            val r = dm.test(id) { s -> busy = s }
            busy = null; tick++
            state.toast(if (r.optBoolean("ok")) "Uji $id lulus." else "Uji $id gagal: ${r.optString("error", r.optString("failedStage"))}")
        }
    }
    val drivers = remember(tick) { dm.list() }
    val sys = remember(tick) { dm.systemLastTest() }

    Row(Modifier.fillMaxSize(), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
        Column(Modifier.weight(0.58f).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            ScreenTitle("Driver GPU", "Driver bawaan Qualcomm atau Turnip lewat libadrenotools — hanya di dalam proses aplikasi, tanpa root, tanpa mengubah driver sistem.")
            busy?.let { Panel { Text(it); LinearProgressIndicator(Modifier.fillMaxWidth(), color = Nsc.Chakra) } }
            Panel(title = "Driver bawaan (Qualcomm)") {
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    StatusPill(if (prefs.selectedDriver == DriverManager.SYSTEM) "Dipakai" else "Cadangan", if (prefs.selectedDriver == DriverManager.SYSTEM) Level.OK else Level.INFO)
                }
                ProbeSummary(sys)
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    NscButton("Uji di proses terpisah", { runTest(DriverManager.SYSTEM) }, enabled = busy == null)
                    if (prefs.selectedDriver != DriverManager.SYSTEM) NscButton("Pakai bawaan", { dm.select(DriverManager.SYSTEM); tick++ })
                }
            }
            drivers.forEach { d ->
                Panel(title = d.name) {
                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        StatusPill(if (d.valid) "Validasi lulus" else "Validasi gagal", if (d.valid) Level.OK else Level.BAD)
                        if (prefs.selectedDriver == d.id) StatusPill("Dipakai", Level.OK)
                        d.lastTest?.let { StatusPill(if (it.optBoolean("ok")) "Uji lulus" else "Uji gagal", if (it.optBoolean("ok")) Level.OK else Level.BAD) }
                    }
                    KeyValue("Vendor / versi driver", "${d.vendor} / ${d.driverVersion}")
                    KeyValue("Versi paket / pembuat", "${d.packageVersion} / ${d.author}")
                    KeyValue("Library", "${d.libraryName} (min API ${d.minApi})")
                    val elf = d.validation.optJSONObject("elf")
                    KeyValue("ELF", "${elf?.optString("machineName")} • ${elf?.optString("soname")}")
                    val probs = d.validation.optJSONArray("problems")
                    if (probs != null) for (i in 0 until probs.length()) Text("✖ ${probs.getString(i)}", color = Nsc.Bad, style = MaterialTheme.typography.bodyMedium)
                    val notes = d.validation.optJSONArray("notes")
                    if (notes != null) for (i in 0 until notes.length()) Text("• ${notes.getString(i)}", color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
                    ProbeSummary(d.lastTest)
                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        NscButton("Uji di proses terpisah", { runTest(d.id) }, enabled = d.valid && busy == null)
                        NscButton("Pakai", { dm.select(d.id)?.let { state.toast(it) }; tick++ }, enabled = d.valid)
                        NscButton("Hapus", { dm.delete(d.id); tick++ })
                    }
                }
            }
        }
        Column(Modifier.weight(0.42f).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            Panel(title = "Impor Turnip") {
                NscButton("Impor paket driver (.zip)", { importer.launch(arrayOf("application/zip", "*/*")) }, primary = true)
                Text("Format AdrenoTools: zip berisi meta.json + file .so. Diperiksa: ABI AArch64, simbol ICD Vulkan, minApi, dependensi. Pengujian berjalan di proses :gpuprobe; bila crash, pilihan otomatis kembali ke driver bawaan.", color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
            }
            Panel(title = "Kandidat untuk Adreno 650") {
                TurnipCandidates.list.forEach { c ->
                    Column(Modifier.fillMaxWidth().background(Nsc.PanelHi, RoundedCornerShape(10.dp)).padding(10.dp)) {
                        Text(c.title, style = MaterialTheme.typography.titleMedium)
                        Text(c.note, color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
                        NscButton("Buka sumber", { runCatching { ctx.startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(c.source))) } }, height = 38.dp)
                    }
                }
            }
            Panel(title = "Perbandingan (uji sintetis)") {
                Text("Belum ada perbandingan pada pertandingan nyata: runtime game belum ada. Angka di bawah berasal dari beban GPU sintetis (fill/copy/clear + verifikasi) dan TIDAK boleh dipakai sebagai bukti performa gameplay.", color = Nsc.Warn, style = MaterialTheme.typography.bodyMedium)
                val rows = listOfNotNull(sys?.let { "Bawaan" to it }) + drivers.mapNotNull { d -> d.lastTest?.let { d.name to it } }
                rows.forEach { (n, r) ->
                    val w = r.optJSONObject("workload")
                    Text(
                        "$n: ${if (r.optBoolean("ok")) "OK" else "GAGAL"} • GPU ${"%.2f".format(w?.optDouble("gpuMsAvg") ?: Double.NaN)} ms • p95 CPU ${"%.2f".format(w?.optDouble("cpuMsP95") ?: Double.NaN)} ms • ${"%.1f".format(w?.optDouble("gpuCopyGBps") ?: Double.NaN)} GB/s • RSS ${r.optLong("rssKiB") / 1024} MiB • BC7 ${r.optJSONObject("formatSampled")?.optBoolean("BC7_UNORM")}",
                        style = MaterialTheme.typography.bodyMedium,
                    )
                }
                if (rows.isEmpty()) Text("Jalankan uji driver bawaan dan Turnip untuk mengisi tabel.", color = Nsc.TextDim)
                Text("Rekomendasi: belum ada. Rekomendasi hanya akan diberikan dari hasil pertandingan nyata di Pad 6.", color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
            }
        }
    }
}

@Composable
private fun ProbeSummary(r: JSONObject?) {
    if (r == null) { Text("Belum diuji.", color = Nsc.TextDim); return }
    Column(verticalArrangement = Arrangement.spacedBy(2.dp)) {
        if (!r.optBoolean("ok")) Text("Gagal di tahap '${r.optString("failedStage", "-")}': ${r.optString("error")} ${r.optString("fallback")}", color = Nsc.Bad, style = MaterialTheme.typography.bodyMedium)
        if (r.has("deviceName")) {
            KeyValue("GPU", "${r.optString("deviceName")} • Vulkan ${r.optString("apiVersion")}")
            KeyValue("Driver", "${r.optString("driverNameVk", "-")} ${r.optString("driverInfo")} (${r.optString("driverVersion")})")
            val fs = r.optJSONObject("formatSampled")
            KeyValue("Tekstur BC (format DDS PC)", if (fs?.optBoolean("BC3_UNORM") == true && fs.optBoolean("BC7_UNORM")) "didukung" else "TIDAK didukung")
            val w = r.optJSONObject("workload")
            if (w != null) KeyValue("Beban sintetis", "data ${if (w.optBoolean("dataVerified")) "terverifikasi" else "SALAH"}, clear ${if (w.optBoolean("imageClearVerified")) "terverifikasi" else "SALAH"}")
        }
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text("ABI proses uji: ${r.optString("processAbi", "-")} • adrenotools: ${r.optBoolean("adrenotoolsLinked")}", color = Nsc.TextDim, style = MaterialTheme.typography.labelMedium)
        }
    }
}
