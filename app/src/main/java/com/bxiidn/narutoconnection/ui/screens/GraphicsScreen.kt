package com.bxiidn.narutoconnection.ui.screens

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
import androidx.compose.material3.FilterChip
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.key
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import com.bxiidn.narutoconnection.core.FileUtil
import com.bxiidn.narutoconnection.core.GraphicsCatalog
import com.bxiidn.narutoconnection.ui.AppState
import com.bxiidn.narutoconnection.ui.components.KeyValue
import com.bxiidn.narutoconnection.ui.components.Level
import com.bxiidn.narutoconnection.ui.components.NscButton
import com.bxiidn.narutoconnection.ui.components.Panel
import com.bxiidn.narutoconnection.ui.components.ScreenTitle
import com.bxiidn.narutoconnection.ui.components.StatusPill
import com.bxiidn.narutoconnection.ui.theme.Nsc
import org.json.JSONObject
import java.io.File

@Composable
fun GraphicsScreen(state: AppState) {
    val prefs = state.services.prefs
    val ctx = LocalContext.current
    var rev by remember { mutableIntStateOf(0) }  // bump to recompose after a pref change
    var running by remember { mutableStateOf(false) }
    var status by remember { mutableStateOf("") }
    var result by remember {
        mutableStateOf(File(state.services.paths.reports, "selftest_latest.json").takeIf { it.isFile }
            ?.let { runCatching { JSONObject(it.readText()) }.getOrNull() })
    }
    val shaderBytes = remember(rev, result) { state.services.paths.shaderCache.walkTopDown().filter { it.isFile }.sumOf { it.length() } }
    Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(14.dp)) {
        ScreenTitle("Grafis", "Opsi aktif disimpan dan dipakai renderer Vulkan native. Opsi terkunci belum punya implementasi.")
        Panel(title = "Renderer Vulkan native") {
            StatusPill("Renderer: tersedia (uji mandiri). Game: belum berjalan", Level.WARN)
            Text(
                "Renderer native (engine/render) membuat device Vulkan pada driver terpilih (Qualcomm bawaan atau Turnip), " +
                    "merender ke target internal (render scale), lalu mem-blit ke viewport 16:10. Tekstur BC diunggah langsung " +
                    "bila driver mendukung, selain itu didekode di CPU. Uji di bawah memakai geometri prosedural, bukan aset game.",
                style = MaterialTheme.typography.bodyMedium, color = Nsc.TextDim,
            )
            Text("Shader/pipeline cache: ${state.services.paths.shaderCache.absolutePath} — ${FileUtil.human(shaderBytes)}",
                style = MaterialTheme.typography.bodyMedium, color = Nsc.TextDim)
            Row(horizontalArrangement = Arrangement.spacedBy(10.dp), verticalAlignment = Alignment.CenterVertically) {
                NscButton(if (running) "Menguji…" else "Uji renderer (driver terpilih)", enabled = !running, onClick = {
                    running = true
                    state.launch {
                        val r = state.services.drivers.rendererSelfTest(prefs.selectedDriver) { status = it }
                        result = r; running = false; status = ""; rev++
                    }
                })
                NscButton("Jalankan runtime engine (adegan uji)", enabled = !running, onClick = {
                    state.services.drivers.runtimeIntent(prefs.selectedDriver)?.let { ctx.startActivity(it) }
                        ?: run { status = "Driver terpilih tidak valid." }
                })
                if (status.isNotEmpty()) Text(status, color = Nsc.TextDim)
            }
            result?.let { r ->
                StatusPill(if (r.optBoolean("pass")) "Uji renderer LULUS" else "Uji renderer GAGAL", if (r.optBoolean("pass")) Level.OK else Level.BAD)
                KeyValue("Driver", r.optString("driverId"))
                KeyValue("GPU", r.optString("gpu"))
                KeyValue("Tekstur BC native", if (r.optBoolean("bcSupported")) "ya" else "tidak (dekode CPU)")
                KeyValue("Target internal", "${r.optInt("internalW")}x${r.optInt("internalH")} (skala ${r.optDouble("renderScale")})")
                KeyValue("FPS cap / 12 frame", "${r.optInt("fpsCap")} / ${"%.0f".format(r.optDouble("pacedMsFor12"))} ms")
                KeyValue("FPS tanpa batas (uji)", "%.0f".format(r.optDouble("uncappedFps")))
                KeyValue("Pipeline cache", "${r.optLong("pipelineCacheBytes")} byte")
                r.optJSONArray("failed")?.takeIf { it.length() > 0 }?.let { KeyValue("Gagal", it.join(", "), Nsc.Bad) }
                r.optString("error").takeIf { it.isNotEmpty() }?.let { KeyValue("Error", it, Nsc.Bad) }
            }
        }
        Panel(title = "Penampil file game (milik Anda)") {
            Text(
                "Membuka model karakter (data/spc/*bod1.xfbin) dan arena (data/stage) langsung dari arsip CPK di folder " +
                    "NSConnection Anda, lewat engine native ARM64 + Vulkan. Pose diam (bind pose), tanpa animasi dan tanpa gameplay. " +
                    "Tekstur hanya dipasang bila hash materialnya cocok dengan tekstur di file yang sama; selain itu bagian " +
                    "tampil abu-abu. Tidak ada yang disalin atau diekstrak ke penyimpanan.",
                style = MaterialTheme.typography.bodyMedium, color = Nsc.TextDim,
            )
            val hasTree = prefs.gameTreeUri != null
            NscButton("Buka penampil file game", enabled = hasTree && !running, onClick = {
                state.services.drivers.runtimeIntent(prefs.selectedDriver, mode = 2)?.let { ctx.startActivity(it) }
                    ?: run { status = "Driver terpilih tidak valid." }
            })
            if (!hasTree) Text("Pilih folder NSConnection dulu di menu Folder Game.", color = Nsc.Warn)
        }
        Panel(title = "Runtime engine: adegan dan aset") {
            Text(
                "Mode duel memakai sistem pertarungan generik engine (gerak, dash, lompat, combo, tahan, energi, skill proyektil, " +
                    "serangan area, AI, kamera duel) dengan figur prosedural. Bukan karakter atau arena dari game.",
                style = MaterialTheme.typography.bodyMedium, color = Nsc.TextDim,
            )
            @Composable
            fun choice(label: String, options: List<String>, cur: Int, offset: Int = 0, set: (Int) -> Unit) {
                Text(label, style = MaterialTheme.typography.titleMedium)
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    options.forEachIndexed { k, o -> FilterChip(selected = cur == k + offset, onClick = { set(k + offset); rev++ }, label = { Text(o) }) }
                }
            }
            val archetypes = listOf("Striker (cepat, combo 4)", "Brawler (berat, launcher)")
            key(rev) {
                choice("Mode awal", listOf("Terakhir", "Jelajah", "Duel"), prefs.runtimeMode, offset = -1) { prefs.runtimeMode = it }
                choice("Pemain", archetypes, prefs.playerArchetype) { prefs.playerArchetype = it }
                choice("Lawan", archetypes, prefs.opponentArchetype) { prefs.opponentArchetype = it }
                choice("AI lawan", listOf("Mudah", "Normal", "Sulit"), prefs.aiLevel) { prefs.aiLevel = it }
            }
            val assetDir = state.services.paths.engineAssets
            val files = remember(rev) {
                assetDir.walkTopDown().filter { it.isFile && it.extension.lowercase() in setOf("obj", "tga", "wav") }
                    .map { it.relativeTo(assetDir).path }.sorted().toList()
            }
            Text("Aset milik pengguna (${assetDir.absolutePath}): OBJ dimuat sebagai properti adegan jelajah (maks. 3, TGA bernama sama " +
                "sebagai tekstur); sfx/hit.wav, sfx/block.wav, sfx/skill.wav, sfx/ko.wav dipakai sebagai suara duel. " +
                "Hanya taruh file yang Anda berhak pakai.", style = MaterialTheme.typography.bodyMedium, color = Nsc.TextDim)
            if (files.isEmpty()) Text("Belum ada file OBJ/TGA/WAV.", color = Nsc.TextDim)
            files.take(30).forEach { KeyValue(it.substringAfterLast('.').uppercase(), it) }
            NscButton("Muat ulang daftar", onClick = { rev++ })
            val last = remember(rev) {
                File(state.services.paths.reports, "runtime_latest.json").takeIf { it.isFile }
                    ?.let { runCatching { JSONObject(it.readText()).optJSONObject("last") }.getOrNull() }
            }
            last?.optJSONObject("checks")?.let { c ->
                val names = c.keys().asSequence().toList()
                val ok = names.count { c.optBoolean(it) }
                StatusPill("Uji interaktif terakhir: $ok/${names.size} komponen teramati", if (ok == names.size) Level.OK else Level.WARN)
                names.filter { !c.optBoolean(it) }.takeIf { it.isNotEmpty() }?.let { KeyValue("Belum teramati", it.joinToString(", "), Nsc.Warn) }
            }
        }
        Panel(title = "Opsi") {
            GraphicsCatalog.options.forEach { o ->
                Column(Modifier.fillMaxWidth().background(Nsc.PanelHi.copy(alpha = 0.6f), RoundedCornerShape(10.dp)).padding(10.dp)) {
                    Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.SpaceBetween) {
                        Text(o.label, style = MaterialTheme.typography.titleMedium)
                        StatusPill(if (o.available) "Aktif" else "Terkunci", if (o.available) Level.OK else Level.WARN)
                    }
                    if (o.available && o.choices.size > 1) {
                        val cur = remember(rev) { GraphicsCatalog.current(o.id, prefs) }
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            o.choices.forEach { c ->
                                FilterChip(selected = cur == c, onClick = { GraphicsCatalog.apply(o.id, c, prefs); rev++ }, label = { Text(c) })
                            }
                        }
                    } else {
                        Text("Pilihan: ${o.choices.joinToString(" / ")}", color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
                    }
                    Text(o.reason, color = if (o.available) Nsc.TextDim else Nsc.Warn, style = MaterialTheme.typography.bodyMedium)
                }
            }
        }
    }
}
