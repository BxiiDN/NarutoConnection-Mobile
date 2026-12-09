package com.bxiidn.narutoconnection.ui.screens

import android.app.ActivityManager
import android.os.Build
import android.os.StatFs
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import com.bxiidn.narutoconnection.BuildConfig
import com.bxiidn.narutoconnection.core.FileUtil
import com.bxiidn.narutoconnection.nativebridge.NativeCore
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
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream

data class Stage(val name: String, val level: Level, val status: String, val evidence: String)

fun testStages(state: AppState): List<Stage> {
    val r = state.report
    val probes = r?.optJSONArray("assetProbe")
    var recognized = 0
    var sampled = 0
    var xfbinSampled = 0
    var xfbinOk = 0
    if (probes != null) for (i in 0 until probes.length()) {
        val per = probes.getJSONObject(i).optJSONObject("perExtension") ?: continue
        per.keys().forEach { ext ->
            val m = per.getJSONObject(ext).optJSONObject("magic") ?: return@forEach
            m.keys().forEach { k ->
                val n = m.optInt(k); sampled += n
                val ok = !k.contains("tidak-dikenal") && !k.contains("di-luar")
                if (ok) recognized += n
                if (ext == ".xfbin") { xfbinSampled += n; if (k.contains("NUCC")) xfbinOk += n }
            }
        }
    }
    val cpkOk = (r?.optInt("cpkValid") ?: 0) > 0 && recognized > 0
    val assetsOk = cpkOk && (xfbinSampled == 0 || xfbinOk == xfbinSampled)
    val blocked = "Diblokir: modul game ARM64 belum ada"
    val sys = state.services.drivers.systemLastTest()
    return listOf(
        Stage("1. Pemuatan aset (CPK/XFBIN oleh kode ARM64)", if (assetsOk) Level.OK else Level.WARN,
            when { r == null -> "Belum diuji"; assetsOk -> "Lulus (uji aset)"; cpkOk -> "Sebagian: TOC CPK terbaca, isi XFBIN belum"; else -> "Gagal" },
            if (r == null) "Jalankan scan." else "CPK valid ${r.optInt("cpkValid")}, entri ${r.optLong("cpkEntriesTotal")}, sampel dikenali $recognized/$sampled, XFBIN bertanda NUCC $xfbinOk/$xfbinSampled"),
        Stage("2. Eksekusi kode game ARM64", Level.BAD, blocked, r?.optJSONObject("arm64Module")?.optString("reason") ?: "-"),
        Stage("3. Menu utama", Level.BAD, blocked, "Bergantung pada tahap 2."),
        Stage("4. Pemilihan karakter", Level.BAD, blocked, "Bergantung pada tahap 3."),
        Stage("5. Satu pertandingan lengkap", Level.BAD, blocked, "Bergantung pada tahap 4."),
        Stage("6. Audio", Level.BAD, blocked, "Format nus3bank/BNSF dikenali di scan; pemutaran butuh runtime."),
        Stage("7. Kontrol", Level.WARN, "Uji input launcher tersedia; dalam game diblokir", "Layout sentuh multitouch, gamepad, remap dapat diuji di Kontrol → Uji input."),
        Stage("8. Save/load", Level.WARN, "Pengelolaan file tersedia; load dalam game diblokir", "Profil, cadangan, impor/ekspor berfungsi."),
        Stage("9. Mods", Level.WARN, "Overlay tersusun; penerapan dalam game diblokir", "prepared/vfs_overlay.json"),
        Stage("10. Background/resume", Level.BAD, blocked, "Launcher mencatat pause/resume di log."),
        Stage("11. Beberapa pertandingan berulang", Level.BAD, blocked, "-"),
        Stage("Sintetis: driver Vulkan bawaan", if (sys?.optBoolean("ok") == true) Level.OK else Level.INFO,
            if (sys == null) "Belum diuji" else if (sys.optBoolean("ok")) "Lulus (sintetis)" else "Gagal", "BUKAN bukti gameplay."),
    )
}

@Composable
fun DiagnosticsScreen(state: AppState) {
    val ctx = LocalContext.current
    val paths = state.services.paths
    var tick by remember { mutableIntStateOf(0) }
    val abi = remember { runCatching { JSONObject(NativeCore.abiInfo()) }.getOrNull() }
    val mem = remember(tick) {
        val am = ctx.getSystemService(ActivityManager::class.java)
        ActivityManager.MemoryInfo().also { am?.getMemoryInfo(it) }
    }
    val stat = remember(tick) { StatFs(ctx.filesDir.absolutePath) }
    val exporter = rememberLauncherForActivityResult(ActivityResultContracts.CreateDocument("application/zip")) { uri ->
        if (uri != null) state.launch {
            runCatching {
                withContext(Dispatchers.IO) {
                    ctx.contentResolver.openOutputStream(uri)?.use { os ->
                        ZipOutputStream(os).use { z ->
                            fun add(dir: File, prefix: String) = dir.walkTopDown().filter { it.isFile && it.length() < (32L shl 20) }.forEach { f ->
                                z.putNextEntry(ZipEntry(prefix + f.relativeTo(dir).path)); f.inputStream().use { it.copyTo(z) }; z.closeEntry()
                            }
                            add(paths.reports, "reports/"); add(paths.logs, "logs/"); add(paths.config, "config/")
                            z.putNextEntry(ZipEntry("stages.json"))
                            z.write(JSONArray(testStages(state).map { JSONObject().put("stage", it.name).put("status", it.status).put("evidence", it.evidence) }).toString(2).toByteArray())
                            z.closeEntry()
                            z.putNextEntry(ZipEntry("device.json"))
                            z.write(deviceJson(ctx).toString(2).toByteArray()); z.closeEntry()
                        }
                    }
                }
            }.onSuccess { state.toast("Paket diagnostik diekspor.") }.onFailure { state.toast("Ekspor gagal: ${it.message}") }
        }
    }
    Row(Modifier.fillMaxSize(), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
        Column(Modifier.weight(0.55f).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            ScreenTitle("Diagnostik", "Tahap uji bertahap. Uji sintetis dipisahkan dari bukti gameplay.")
            Panel(title = "Tahap uji") {
                testStages(state).forEach { s ->
                    Column {
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            Text(s.name, style = MaterialTheme.typography.titleMedium, modifier = Modifier.weight(1f))
                            StatusPill(s.status, s.level)
                        }
                        Text(s.evidence, color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
                    }
                }
            }
        }
        Column(Modifier.weight(0.45f).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            Panel(title = "Perangkat") {
                KeyValue("Model", "${Build.MANUFACTURER} ${Build.MODEL} (${Build.DEVICE})")
                KeyValue("SoC", if (Build.VERSION.SDK_INT >= 31) "${Build.SOC_MANUFACTURER} ${Build.SOC_MODEL}" else Build.HARDWARE)
                KeyValue("Android", "${Build.VERSION.RELEASE} (API ${Build.VERSION.SDK_INT})")
                KeyValue("ABI", Build.SUPPORTED_ABIS.joinToString())
                KeyValue("RAM", "${FileUtil.human(mem.availMem)} bebas dari ${FileUtil.human(mem.totalMem)}")
                KeyValue("Penyimpanan aplikasi", "${FileUtil.human(stat.availableBytes)} bebas dari ${FileUtil.human(stat.totalBytes)}")
                KeyValue("Kode native", "${abi?.optString("abi")} • ${abi?.optString("library")}")
                KeyValue("Versi launcher", "${BuildConfig.VERSION_NAME} (${BuildConfig.VERSION_CODE})")
            }
            Panel(title = "Laporan") {
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    NscButton("Ekspor paket diagnostik (.zip)", { exporter.launch("nsc_diagnostik_${System.currentTimeMillis() / 1000}.zip") }, primary = true)
                    NscButton("Segarkan", { tick++ })
                }
                Text("Berisi: laporan scan, hasil uji driver, log, konfigurasi, status tahap uji, info perangkat. Tidak berisi file game.", color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
            }
            Panel(title = "Log terbaru") {
                val tail = remember(tick) { File(paths.logs, "app.log").takeIf { it.isFile }?.readLines()?.takeLast(30) ?: emptyList() }
                tail.forEach { Text(it, style = MaterialTheme.typography.labelMedium, color = Nsc.TextDim) }
            }
        }
    }
}

fun deviceJson(ctx: android.content.Context): JSONObject {
    val am = ctx.getSystemService(ActivityManager::class.java)
    val mi = ActivityManager.MemoryInfo().also { am?.getMemoryInfo(it) }
    return JSONObject()
        .put("manufacturer", Build.MANUFACTURER).put("model", Build.MODEL).put("device", Build.DEVICE)
        .put("soc", if (Build.VERSION.SDK_INT >= 31) "${Build.SOC_MANUFACTURER} ${Build.SOC_MODEL}" else Build.HARDWARE)
        .put("android", Build.VERSION.RELEASE).put("api", Build.VERSION.SDK_INT)
        .put("abis", JSONArray(Build.SUPPORTED_ABIS.toList())).put("ramTotal", mi.totalMem).put("ramAvail", mi.availMem)
        .put("fingerprint", Build.FINGERPRINT)
        .put("launcherVersion", BuildConfig.VERSION_NAME)
}
