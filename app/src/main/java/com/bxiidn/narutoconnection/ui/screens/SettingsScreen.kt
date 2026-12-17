package com.bxiidn.narutoconnection.ui.screens

import android.app.ActivityManager
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.PickVisualMediaRequest
import androidx.activity.result.contract.ActivityResultContracts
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
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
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
import androidx.compose.ui.draw.clip
import androidx.compose.ui.focus.onFocusChanged
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.unit.dp
import com.bxiidn.narutoconnection.BuildConfig
import com.bxiidn.narutoconnection.core.FileUtil
import com.bxiidn.narutoconnection.driver.DriverManager
import com.bxiidn.narutoconnection.driver.DriverPackage
import com.bxiidn.narutoconnection.ui.AppState
import com.bxiidn.narutoconnection.ui.components.ApplyBar
import com.bxiidn.narutoconnection.ui.components.HLine
import com.bxiidn.narutoconnection.ui.components.KeyValue
import com.bxiidn.narutoconnection.ui.components.NscButton
import com.bxiidn.narutoconnection.ui.components.Panel
import com.bxiidn.narutoconnection.ui.components.ToggleRow
import com.bxiidn.narutoconnection.ui.theme.Nsc
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import org.json.JSONObject

enum class SettingsTab(val label: String) {
    GPU("GPU Driver"), DRIVERS("Driver Manager"), ENGINE("Engine"), MODS("Mods"), DIAGNOSTICS("Diagnostics"), LAUNCHER("Launcher"),
}

@Composable
fun SettingsScreen(state: AppState) {
    Column(Modifier.fillMaxSize()) {
        Row(Modifier.fillMaxWidth().padding(start = 48.dp, end = 48.dp, top = 22.dp), horizontalArrangement = Arrangement.spacedBy(26.dp)) {
            SettingsTab.entries.forEach { t ->
                val on = state.settingsTab == t
                var focused by remember { mutableStateOf(false) }
                Column(
                    Modifier.testTag("settings_${t.name}").onFocusChanged { focused = it.isFocused }
                        .selectable(on, role = Role.Tab) { state.settingsTab = t }.padding(top = 10.dp),
                    horizontalAlignment = Alignment.CenterHorizontally,
                ) {
                    Text(t.label, color = if (focused) Nsc.Chakra else if (on) Nsc.Text else Nsc.TextDim,
                        style = if (on) MaterialTheme.typography.titleMedium else MaterialTheme.typography.bodyLarge)
                    Spacer(Modifier.height(9.dp))
                    Box(Modifier.width(48.dp).height(3.dp).background(if (on) Nsc.Orange else androidx.compose.ui.graphics.Color.Transparent))
                }
            }
        }
        HLine(Nsc.Orange.copy(alpha = 0.25f))
        Box(Modifier.weight(1f).fillMaxWidth()) {
            when (state.settingsTab) {
                SettingsTab.GPU -> GpuDriverTab(state)
                else -> Box(Modifier.fillMaxSize().padding(start = 48.dp, end = 48.dp, top = 18.dp, bottom = 14.dp)) {
                    when (state.settingsTab) {
                        SettingsTab.DRIVERS -> DriverScreen(state)
                        SettingsTab.ENGINE -> EngineToolsScreen(state)
                        SettingsTab.MODS -> ModsScreen(state)
                        SettingsTab.DIAGNOSTICS -> DiagnosticsScreen(state)
                        else -> LauncherTab(state)
                    }
                }
            }
        }
    }
}

/** The four rows of the driver list. SYSTEM is the driver Android loads; the rest are packages the user imported. */
enum class DriverKind(val label: String) { SYSTEM("System Default"), QUALCOMM("Qualcomm Driver"), TURNIP("Mesa Turnip"), CUSTOM("Custom Driver") }

fun driverKind(vendor: String, name: String, description: String): DriverKind {
    val s = "$vendor $name $description".lowercase()
    return when {
        "turnip" in s || "mesa" in s || "freedreno" in s -> DriverKind.TURNIP
        "qualcomm" in s || "adreno" in s -> DriverKind.QUALCOMM
        else -> DriverKind.CUSTOM
    }
}

@Composable
private fun GpuDriverTab(state: AppState) {
    val dm = state.services.drivers
    val prefs = state.services.prefs
    val ctx = LocalContext.current
    var tick by remember { mutableIntStateOf(0) }
    var busy by remember { mutableStateOf<String?>(null) }
    val drivers = remember(tick) { dm.list() }
    val active = prefs.selectedDriver
    var draft by remember { mutableStateOf(active) }
    fun kindOf(d: DriverPackage) = driverKind(d.vendor, d.name, d.description)
    val probe: JSONObject? = remember(tick) { if (active == DriverManager.SYSTEM) dm.systemLastTest() else dm.get(active)?.lastTest }
    val activeKind = if (active == DriverManager.SYSTEM) DriverKind.SYSTEM else drivers.firstOrNull { it.id == active }?.let(::kindOf) ?: DriverKind.CUSTOM

    val importer = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) state.launch {
            withContext(Dispatchers.IO) { dm.import(uri) }
                .onSuccess { tick++; if (it.valid) { draft = it.id; state.toast("'${it.name}' diimpor. Tekan Apply untuk menguji lalu memakainya.") } else state.toast("Paket diimpor tetapi gagal validasi (lihat Driver Manager).") }
                .onFailure { state.toast("Impor gagal: ${it.message}") }
        }
    }
    fun refresh() { if (busy == null) state.launch {
        busy = "Menguji driver aktif…"
        val r = dm.test(active) { busy = it }
        busy = null; tick++
        state.toast(if (r.optBoolean("ok")) "Informasi driver diperbarui." else "Uji gagal: ${r.optString("error")}")
    } }
    /** A custom driver is used only after it passed the probe in its own process. */
    fun apply() { if (busy == null) state.launch {
        val id = draft
        if (id != DriverManager.SYSTEM && dm.get(id)?.lastTest?.optBoolean("ok") != true) {
            busy = "Menguji driver sebelum dipakai…"
            val r = dm.test(id) { busy = it }
            busy = null
            if (!r.optBoolean("ok")) { draft = prefs.selectedDriver; tick++; state.toast("Driver gagal uji dan tidak dipakai: ${r.optString("error")}"); return@launch }
        }
        val err = dm.select(id)
        state.toast(err ?: "Driver dipakai pada peluncuran engine berikutnya."); tick++
    } }

    Column(Modifier.fillMaxSize()) {
        Row(Modifier.weight(1f).fillMaxWidth().padding(start = 48.dp, end = 48.dp, top = 20.dp)) {
            Column(Modifier.weight(0.46f).fillMaxHeight().verticalScroll(rememberScrollState())) {
                val none = "belum diuji"
                val gl = remember { ctx.getSystemService(ActivityManager::class.java)?.deviceConfigurationInfo?.glEsVersion ?: "-" }
                InfoRow("GPU Name", probe?.optString("deviceName")?.ifEmpty { null } ?: none)
                InfoRow("GPU Vendor", when (probe?.optString("vendorId")?.lowercase()) { null, "" -> none; "0x5143", "0x00005143" -> "Qualcomm"; else -> probe.optString("vendorId") })
                InfoRow("Driver Version", probe?.let { p -> (p.optString("driverInfo").ifEmpty { p.optString("driverVersion") }) }?.ifEmpty { null } ?: none)
                InfoRow("Graphics API", "Vulkan")
                InfoRow("Vulkan Version", probe?.optString("apiVersion")?.ifEmpty { null } ?: none)
                InfoRow("OpenGL Version", "ES $gl")
                Row(Modifier.fillMaxWidth().height(52.dp), verticalAlignment = Alignment.CenterVertically) {
                    Text("Active Driver", Modifier.weight(1f), color = Nsc.TextDim, style = MaterialTheme.typography.bodyLarge)
                    Text(activeKind.label, color = androidx.compose.ui.graphics.Color.White, style = MaterialTheme.typography.labelLarge,
                        modifier = Modifier.background(Nsc.OrangeDeep, CircleShape).padding(horizontal = 12.dp, vertical = 4.dp))
                }
                Spacer(Modifier.height(12.dp))
                NscButton(busy ?: "Refresh Driver Information", ::refresh, enabled = busy == null, tint = true)
            }
            Box(Modifier.padding(horizontal = 40.dp).width(1.dp).fillMaxHeight().background(Nsc.Orange.copy(alpha = 0.22f)))
            Column(Modifier.weight(0.46f).fillMaxHeight().verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(13.dp)) {
                Text("Select Driver", style = MaterialTheme.typography.titleLarge)
                DriverRow(DriverKind.SYSTEM.label, "Bawaan perangkat", draft == DriverManager.SYSTEM) { draft = DriverManager.SYSTEM }
                for (k in listOf(DriverKind.QUALCOMM, DriverKind.TURNIP, DriverKind.CUSTOM)) {
                    val own = drivers.filter { kindOf(it) == k }
                    if (own.isEmpty()) DriverRow(k.label, "Belum ada. Ketuk untuk mengimpor paket .zip", false) { importer.launch(arrayOf("application/zip", "*/*")) }
                    else own.forEach { d ->
                        val st = when { !d.valid -> "gagal validasi"; d.lastTest == null -> "belum diuji"; d.lastTest.optBoolean("ok") -> "lulus uji"; else -> "gagal uji" }
                        DriverRow(k.label, "${d.name} · $st", draft == d.id, enabled = d.valid) { draft = d.id }
                    }
                }
            }
        }
        ApplyBar(draft != active && busy == null, { draft = DriverManager.SYSTEM }, ::apply)
    }
}

@Composable
private fun InfoRow(k: String, v: String) {
    Row(Modifier.fillMaxWidth().height(52.dp), verticalAlignment = Alignment.CenterVertically) {
        Text(k, color = Nsc.TextDim, style = MaterialTheme.typography.bodyLarge)
        Text(v, Modifier.weight(1f).padding(start = 16.dp), color = Nsc.Text, style = MaterialTheme.typography.titleMedium, maxLines = 1,
            textAlign = androidx.compose.ui.text.style.TextAlign.End)
    }
    HLine(Nsc.Orange.copy(alpha = 0.22f))
}

@Composable
private fun DriverRow(title: String, sub: String, on: Boolean, enabled: Boolean = true, onClick: () -> Unit) {
    var focused by remember { mutableStateOf(false) }
    val sh = RoundedCornerShape(12.dp)
    Row(
        Modifier.fillMaxWidth().heightIn(min = 66.dp).clip(sh).background(if (on) Nsc.Orange.copy(alpha = 0.22f) else Nsc.PanelHi.copy(alpha = 0.7f), sh)
            .border(if (on || focused) 2.dp else 1.dp, if (focused) Nsc.Chakra else if (on) Nsc.Orange else Nsc.Line, sh)
            .onFocusChanged { focused = it.isFocused }.selectable(on, enabled, Role.RadioButton, onClick).padding(horizontal = 20.dp, vertical = 10.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Box(Modifier.size(24.dp).border(2.dp, if (on) Nsc.Orange else Nsc.TextDim.copy(alpha = 0.6f), CircleShape), contentAlignment = Alignment.Center) {
            if (on) Box(Modifier.size(13.dp).background(Nsc.Orange, CircleShape))
        }
        Spacer(Modifier.width(14.dp))
        Column {
            Text(title, style = MaterialTheme.typography.titleMedium, color = if (enabled) Nsc.Text else Nsc.TextDim)
            Text(sub, style = MaterialTheme.typography.labelMedium, color = Nsc.TextDim, maxLines = 1)
        }
    }
}

@Composable
private fun LauncherTab(state: AppState) {
    val ctx = LocalContext.current
    val prefs = state.services.prefs
    val bg = state.services.paths.background
    var animate by remember { mutableStateOf(prefs.animateBackground) }
    val has = remember(state.lookVersion) { bg.isFile }
    val picker = rememberLauncherForActivityResult(ActivityResultContracts.PickVisualMedia()) { uri ->
        if (uri != null) state.launch {
            runCatching {
                withContext(Dispatchers.IO) {
                    val part = java.io.File(bg.parentFile, "background.part")
                    ctx.contentResolver.openInputStream(uri)?.let { FileUtil.copy(it, part.outputStream()) } ?: error("gambar tidak dapat dibuka")
                    check(part.renameTo(bg)) { "gambar tidak dapat disimpan" }
                }
            }.onSuccess { state.lookVersion++; state.toast("Gambar latar dipasang.") }.onFailure { state.toast("Gagal: ${it.message}") }
        }
    }
    Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(14.dp)) {
        Panel(title = "Tampilan Home") {
            Text("Pasang gambar Anda sendiri di sisi kanan Home. Gambar disalin ke penyimpanan aplikasi di perangkat ini saja dan tidak ikut di APK atau repositori.",
                color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
            Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                NscButton(if (has) "Ganti gambar" else "Pilih gambar", { picker.launch(PickVisualMediaRequest(ActivityResultContracts.PickVisualMedia.ImageOnly)) }, primary = true)
                if (has) NscButton("Kembali ke seni bawaan", { bg.delete(); state.lookVersion++ })
            }
            ToggleRow("Animasi bara di latar belakang", animate) { animate = it; prefs.animateBackground = it; state.lookVersion++ }
        }
        Panel(title = "Tentang") {
            KeyValue("Versi launcher", "${BuildConfig.VERSION_NAME} (${BuildConfig.VERSION_CODE})")
            KeyValue("Lisensi", "MIT, kode sumber terbuka")
            KeyValue("Kode sumber", "github.com/BxiiDN/NarutoConnection-Mobile")
            Text("Proyek penggemar, tidak berafiliasi dengan pemegang hak game. Tidak ada file game di dalam aplikasi.", color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
        }
    }
}
