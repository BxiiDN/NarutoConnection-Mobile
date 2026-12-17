@file:OptIn(androidx.compose.material3.ExperimentalMaterial3Api::class)

package com.bxiidn.narutoconnection.ui.screens

import android.content.Intent
import android.provider.Settings
import android.view.KeyEvent
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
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
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Slider
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import com.bxiidn.narutoconnection.controls.Combos
import com.bxiidn.narutoconnection.controls.ControlElement
import com.bxiidn.narutoconnection.controls.ControlLayout
import com.bxiidn.narutoconnection.controls.ControlProfiles
import com.bxiidn.narutoconnection.controls.ElementKind
import com.bxiidn.narutoconnection.controls.GameAction
import com.bxiidn.narutoconnection.controls.TouchOverlay
import com.bxiidn.narutoconnection.controls.layoutWarnings
import com.bxiidn.narutoconnection.input.InputSource
import com.bxiidn.narutoconnection.ui.AppState
import com.bxiidn.narutoconnection.ui.components.BottomBar
import com.bxiidn.narutoconnection.ui.components.FireSlider
import com.bxiidn.narutoconnection.ui.components.KeyValue
import com.bxiidn.narutoconnection.ui.components.Level
import com.bxiidn.narutoconnection.ui.components.NscButton
import com.bxiidn.narutoconnection.ui.components.Panel
import com.bxiidn.narutoconnection.ui.components.ScreenTitle
import com.bxiidn.narutoconnection.ui.components.StatusPill
import com.bxiidn.narutoconnection.ui.theme.Nsc
import org.json.JSONObject
import kotlin.math.roundToInt

@Composable
fun ControlsScreen(state: AppState) {
    var tab by remember { mutableIntStateOf(0) }
    Column(Modifier.fillMaxSize()) {
        Row(Modifier.fillMaxWidth().padding(start = 40.dp, end = 40.dp, top = 22.dp, bottom = 10.dp), verticalAlignment = Alignment.CenterVertically) {
            Box(Modifier.weight(1f)) { ScreenTitle("Touch Control Settings") }
            Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                listOf("Touch Layout", "Gamepad", "Bluetooth", "Input Test").forEachIndexed { i, t ->
                    NscButton(t, { tab = i }, height = 38.dp, tint = tab == i)
                }
            }
        }
        if (tab == 0) LayoutEditor(state) else Box(Modifier.weight(1f).fillMaxWidth().padding(start = 40.dp, end = 40.dp, top = 6.dp, bottom = 12.dp)) {
            when (tab) { 1 -> GamepadPanel(state); 2 -> BluetoothPanel(state); else -> InputTestPanel(state) }
        }
    }
}

@Composable
private fun LayoutEditor(state: AppState) {
    val profiles = state.services.controls
    val prefs = state.services.prefs
    var profileName by remember { mutableStateOf(prefs.activeControlProfile) }
    var layout by remember { mutableStateOf(profiles.load(profileName)) }
    var selected by remember { mutableStateOf<String?>(null) }
    var edit by remember { mutableStateOf(true) }
    var dirty by remember { mutableStateOf(false) }
    var newName by remember { mutableStateOf("") }
    var menu by remember { mutableStateOf(false) }
    var pressedText by remember { mutableStateOf("") }
    val ctx = LocalContext.current
    val snap by state.services.input.state.collectAsState()
    val hideForPad = !edit && prefs.autoSwitchOverlay && snap.source == InputSource.GAMEPAD

    val exporter = rememberLauncherForActivityResult(ActivityResultContracts.CreateDocument("application/json")) { uri ->
        if (uri != null) runCatching {
            ctx.contentResolver.openOutputStream(uri)?.use { it.write(layout.toJson().toString(2).toByteArray()) }
            state.toast("Layout diekspor.")
        }.onFailure { state.toast("Ekspor gagal: ${it.message}") }
    }
    val importer = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) runCatching {
            val text = ctx.contentResolver.openInputStream(uri)?.use { it.readBytes().toString(Charsets.UTF_8) } ?: error("kosong")
            val l = ControlLayout.fromJson(JSONObject(text))
            val name = ControlProfiles.sanitize(l.name)
            profiles.save(name, l)
            profileName = name; layout = l; selected = null; dirty = false
            state.toast("Layout '$name' diimpor.")
        }.onFailure { state.toast("Impor gagal: ${it.message}") }
    }

    fun update(e: ControlElement) {
        layout = layout.copy(elements = layout.elements.map { if (it.id == e.id) e else it }); dirty = true
    }

    var more by remember { mutableStateOf(false) }
    var sizePct by remember { mutableFloatStateOf(100f) }   // applied to every button since the layout was loaded
    val screen = ctx.resources.displayMetrics.let { maxOf(it.widthPixels, it.heightPixels) / it.density to minOf(it.widthPixels, it.heightPixels) / it.density }
    fun replace(l: ControlLayout, changed: Boolean) { layout = l; selected = null; dirty = changed; sizePct = 100f }
    fun apply() { profiles.save(profileName, layout.copy(name = profileName)); prefs.activeControlProfile = profileName; dirty = false; sizePct = 100f; state.toast("Layout '$profileName' disimpan dan dipakai.") }

    Column(Modifier.fillMaxSize()) {
    Row(Modifier.weight(1f).fillMaxWidth()) {
        Box(Modifier.weight(0.64f).fillMaxHeight().padding(start = if (more) 24.dp else 40.dp, end = if (more) 12.dp else 40.dp, bottom = 10.dp), contentAlignment = Alignment.Center) {
            BoxWithConstraints(
                Modifier.aspectRatio(16f / 10f, matchHeightConstraintsFirst = !more).clip(RoundedCornerShape(12.dp)).background(Color(0xFF0C0D10))
                    .border(1.dp, Nsc.Line, RoundedCornerShape(12.dp)).drawBehind {
                        val g = size.width / 24f
                        for (n in 1 until 24) drawLine(Nsc.Orange.copy(alpha = if (n == 12) 0.22f else 0.10f), Offset(n * g, 0f), Offset(n * g, size.height), 1f)
                        for (n in 1 until 15) drawLine(Nsc.Orange.copy(alpha = 0.10f), Offset(0f, n * g), Offset(size.width, n * g), 1f)
                    },
            ) {
                val k = maxWidth.value / screen.first
                val warnings = layoutWarnings(layout, screen.first, screen.first * 10f / 16f)
                if (hideForPad) Text("Gamepad aktif: overlay disembunyikan. Sentuh layar untuk menampilkan.", color = Nsc.Chakra,
                    modifier = Modifier.align(Alignment.Center))
                TouchOverlay(
                    modifier = Modifier.alpha(if (hideForPad) 0f else 1f), sizeScale = k,
                    layout = layout, editMode = edit, selectedId = selected,
                    onSelect = { selected = it },
                    onMove = { id, x, y -> layout.elements.firstOrNull { it.id == id }?.let { update(it.copy(x = x, y = y)) } },
                    onInput = { a, mx, my ->
                        pressedText = (a.map { it.label } + if (mx != 0f || my != 0f) listOf("Gerak(%.2f, %.2f)".format(mx, my)) else emptyList()).joinToString()
                        state.services.input.setTouch(a, mx, my)
                    },
                )
                val hint = if (!edit) pressedText.ifEmpty { "Mode uji: sentuh tombol, boleh beberapa sekaligus" } else if (warnings.isNotEmpty()) warnings.take(2).joinToString("\n") else ""
                if (hint.isNotEmpty()) Text(hint, color = if (edit) Nsc.Warn else Nsc.Chakra, style = MaterialTheme.typography.labelMedium,
                    modifier = Modifier.align(Alignment.TopCenter).padding(top = 34.dp))
            }
        }
        if (more) Column(Modifier.weight(0.36f).fillMaxHeight().padding(end = 24.dp, bottom = 10.dp).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            Panel(Modifier.fillMaxWidth(), title = "Profil") {
                Box {
                    NscButton("Profil: $profileName ▾", { menu = true })
                    DropdownMenu(expanded = menu, onDismissRequest = { menu = false }) {
                        profiles.names().forEach { n ->
                            DropdownMenuItem(text = { Text(n) }, onClick = {
                                menu = false; profileName = n; replace(profiles.load(n), false)
                            })
                        }
                    }
                }
                OutlinedTextField(newName, { newName = it }, label = { Text("Nama profil baru") }, singleLine = true, modifier = Modifier.fillMaxWidth())
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    NscButton("Duplikat", {
                        val n = ControlProfiles.sanitize(newName.ifBlank { "$profileName salinan" })
                        profiles.save(n, layout.copy(name = n)); profileName = n; newName = ""; dirty = false
                    })
                    NscButton("Hapus", {
                        if (profileName == "default") state.toast("Profil default tidak dapat dihapus.") else {
                            profiles.delete(profileName); profileName = "default"; prefs.activeControlProfile = "default"; replace(profiles.load("default"), false)
                        }
                    })
                }
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    NscButton("Impor", { importer.launch(arrayOf("application/json", "*/*")) })
                    NscButton("Ekspor", { exporter.launch("nsc_layout_$profileName.json") })
                }
            }
            val sel = layout.elements.firstOrNull { it.id == selected }
            Panel(Modifier.fillMaxWidth(), title = if (sel == null) "Pilih tombol di pratinjau" else "Tombol: ${sel.label}") {
                if (sel != null) {
                    LabeledSlider("Ukuran", sel.sizeDp, 32f..240f, "%.0f dp") { update(sel.copy(sizeDp = it)) }
                    LabeledSlider("Transparansi", sel.opacity, 0.1f..1f, "%.2f") { update(sel.copy(opacity = it)) }
                    LabeledSlider("Area sentuh", sel.hitboxScale, 0.8f..2f, "%.2fx") { update(sel.copy(hitboxScale = it)) }
                    if (sel.kind == ElementKind.STICK) {
                        LabeledSlider("Sensitivitas", sel.sensitivity, 0.3f..3f, "%.2fx") { update(sel.copy(sensitivity = it)) }
                        LabeledSlider("Deadzone", sel.deadzone, 0f..0.5f, "%.2f") { update(sel.copy(deadzone = it)) }
                    }
                    if (sel.kind == ElementKind.BUTTON || sel.kind == ElementKind.COMBO) MappingPicker(sel) { update(it) }
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Switch(sel.visible, { update(sel.copy(visible = it)) })
                        Spacer(Modifier.width(8.dp)); Text("Tampilkan")
                    }
                }
                Text("Tambah tombol:", color = Nsc.TextDim)
                val used = layout.elements.map { it.mapping }.toSet()
                val addable = GameAction.entries.filter { it.name !in used && !it.name.startsWith("ITEM_") }.map { it.name to it.label } +
                    Combos.list.filter { it.id !in used }.map { it.id to it.label }
                addable.take(6).forEach { (m, label) ->
                    NscButton("+ $label", {
                        val kind = if (Combos.byId(m) != null) ElementKind.COMBO else ElementKind.BUTTON
                        val e = ControlElement("el_${System.currentTimeMillis()}", kind, m, 0.5f, 0.55f, 60f)
                        layout = layout.copy(elements = layout.elements + e); selected = e.id; dirty = true
                    }, height = 40.dp)
                }
            }
        }
    }
    val one = layout.elements.firstOrNull { it.id == selected }
    BottomBar(left = {
        Column(Modifier.width(176.dp)) {
            Text(if (one != null) "${one.label}: ${one.sizeDp.roundToInt()} dp" else "Button Size: ${sizePct.roundToInt()}%", color = Nsc.TextDim, style = MaterialTheme.typography.labelMedium, maxLines = 1)
            if (one != null) FireSlider(one.sizeDp, 32f..240f, { update(one.copy(sizeDp = it)) })
            else FireSlider(sizePct, 60f..150f, { v ->
                val f = v / sizePct; sizePct = v; dirty = true
                layout = layout.copy(elements = layout.elements.map { it.copy(sizeDp = (it.sizeDp * f).coerceIn(28f, 260f)) })
            })
        }
        val op = one?.opacity ?: layout.elements.map { it.opacity }.average().toFloat()
        Column(Modifier.width(176.dp)) {
            Text("Button Opacity: ${(op * 100).roundToInt()}%", color = Nsc.TextDim, style = MaterialTheme.typography.labelMedium, maxLines = 1)
            FireSlider(op, 0.1f..1f, { v ->
                if (one != null) update(one.copy(opacity = v)) else { dirty = true; layout = layout.copy(elements = layout.elements.map { it.copy(opacity = v) }) }
            })
        }
        NscButton(if (edit) "Try Layout" else "Edit Layout", { edit = !edit; selected = null }, height = 40.dp, tint = !edit)
        NscButton(if (more) "Less" else "More", { more = !more }, height = 40.dp, tint = more)
        NscButton("Reset Layout", { replace(ControlLayout.default16x10(), true) }, height = 40.dp, tint = true)
    }, right = {
        NscButton("Reset", { replace(profiles.load(profileName), false) }, height = 40.dp, enabled = dirty)
        NscButton("Apply", ::apply, height = 40.dp, primary = true, enabled = dirty || profileName != prefs.activeControlProfile)
    })
    }
}

@Composable
private fun MappingPicker(e: ControlElement, onChange: (ControlElement) -> Unit) {
    var open by remember { mutableStateOf(false) }
    val current = if (e.kind == ElementKind.COMBO) Combos.byId(e.mapping)?.label else GameAction.byName(e.mapping)?.label
    Box {
        NscButton("Pemetaan: ${current ?: e.mapping} ▾", { open = true }, height = 44.dp)
        DropdownMenu(expanded = open, onDismissRequest = { open = false }) {
            GameAction.entries.filter { !it.name.startsWith("ITEM_") }.forEach { a ->
                DropdownMenuItem(text = { Text(a.label + if (!a.verified) " (belum terverifikasi)" else "") }, onClick = {
                    open = false; onChange(e.copy(kind = ElementKind.BUTTON, mapping = a.name))
                })
            }
            Combos.list.forEach { c ->
                DropdownMenuItem(text = { Text("Kombinasi: ${c.label}") }, onClick = { open = false; onChange(e.copy(kind = ElementKind.COMBO, mapping = c.id)) })
            }
        }
    }
}

@Composable
private fun LabeledSlider(label: String, value: Float, range: ClosedFloatingPointRange<Float>, fmt: String, onChange: (Float) -> Unit) {
    Column {
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
            Text(label, color = Nsc.TextDim); Text(fmt.format(value))
        }
        Slider(value = value, onValueChange = onChange, valueRange = range)
    }
}

@Composable
private fun GamepadPanel(state: AppState) {
    val input = state.services.input
    val pads by input.pads.collectAsState()
    var capturing by remember { mutableStateOf<GameAction?>(null) }
    var refresh by remember { mutableIntStateOf(0) }
    var auto by remember { mutableStateOf(state.services.prefs.autoSwitchOverlay) }
    DisposableEffect(Unit) {
        input.onCaptured = { _, _ -> capturing = null; refresh++ }
        onDispose { input.captureFor = null; input.onCaptured = null }
    }
    Row(Modifier.fillMaxSize(), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
        Column(Modifier.weight(0.45f).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            Panel(title = "Gamepad tersambung (USB / Bluetooth)") {
                if (pads.isEmpty()) Text("Tidak ada gamepad. Sambungkan lewat USB-C/OTG atau Bluetooth.", color = Nsc.TextDim)
                pads.forEach { p ->
                    Column(Modifier.fillMaxWidth().background(Nsc.PanelHi, RoundedCornerShape(10.dp)).padding(10.dp)) {
                        Text(p.name, style = MaterialTheme.typography.titleMedium)
                        Text("VID:PID %04x:%04x • %s • getar: %s • trigger analog: %s".format(
                            p.vendorId, p.productId, if (p.external) "eksternal" else "internal",
                            if (p.hasVibrator) "ya" else "tidak", if (p.hasAnalogTriggers) "ya" else "tidak"), color = Nsc.TextDim)
                        if (p.hasVibrator) NscButton("Uji getar", { if (!input.rumble(p.id)) state.toast("Getar gagal.") }, height = 40.dp)
                    }
                }
                Text("Perangkat yang terputus akan terdeteksi lagi otomatis saat tersambung kembali.", color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
            }
            Panel(title = "Pergantian otomatis") {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Switch(auto, { auto = it; state.services.prefs.autoSwitchOverlay = it })
                    Spacer(Modifier.width(8.dp))
                    Text("Sembunyikan overlay sentuh saat gamepad dipakai, tampilkan lagi saat layar disentuh")
                }
            }
        }
        Column(Modifier.weight(0.55f).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            Panel(title = "Remap tombol") {
                androidx.compose.runtime.key(refresh) {
                    GameAction.entries.filter { it.defaultKey != KeyEvent.KEYCODE_UNKNOWN }.forEach { a ->
                        val code = input.keyMap.entries.firstOrNull { it.value == a }?.key
                        Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.SpaceBetween) {
                            Column(Modifier.weight(1f)) {
                                Text(a.label)
                                Text("Bawaan Xbox: ${a.xbox} • Keyboard PC: ${a.keyboard}" + if (!a.verified) " • belum terverifikasi" else "", color = Nsc.TextDim, style = MaterialTheme.typography.labelMedium)
                            }
                            Text(code?.let { KeyEvent.keyCodeToString(it).removePrefix("KEYCODE_") } ?: "—", color = Nsc.Chakra, modifier = Modifier.padding(horizontal = 8.dp))
                            NscButton(if (capturing == a) "Tekan tombol… (batal)" else "Ubah", {
                                if (capturing == a) { capturing = null; input.captureFor = null }
                                else { capturing = a; input.captureFor = a }
                            }, height = 40.dp)
                        }
                    }
                }
                Text("Ganti leader memakai stik kanan kiri/kanan; L2/R2 analog mengikuti pemetaan tombol L2/R2.", color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
                NscButton("Reset ke bawaan", { input.resetMap(); refresh++ })
            }
        }
    }
}

@Composable
private fun BluetoothPanel(state: AppState) {
    val bt = state.services.bluetooth
    val ctx = LocalContext.current
    val found by bt.found.collectAsState()
    val scanning by bt.scanning.collectAsState()
    var granted by remember { mutableStateOf(bt.hasPermissions()) }
    val permLauncher = rememberLauncherForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) { res ->
        granted = res.values.all { it }
        if (!granted) state.toast("Izin Bluetooth ditolak.")
    }
    DisposableEffect(Unit) { onDispose { bt.stopScan() } }
    Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(10.dp)) {
        Panel(title = "Pencarian gamepad Bluetooth") {
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                StatusPill(if (bt.available) (if (bt.enabled) "Bluetooth nyala" else "Bluetooth mati") else "Tidak ada Bluetooth", if (bt.enabled) Level.OK else Level.WARN)
                StatusPill(if (granted) "Izin diberikan" else "Izin belum diberikan", if (granted) Level.OK else Level.WARN)
            }
            Text("Untuk pairing, aktifkan mode pairing di gamepad (mis. tahan tombol Share + PS, atau tombol pair Xbox), lalu cari.", color = Nsc.TextDim)
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                if (!granted) NscButton("Beri izin", { permLauncher.launch(bt.requiredPermissions()) }, primary = true)
                NscButton(if (scanning) "Mencari…" else "Cari perangkat", { bt.startScan()?.let { state.toast(it) } }, enabled = granted && !scanning)
                NscButton("Pengaturan Bluetooth sistem", { ctx.startActivity(Intent(Settings.ACTION_BLUETOOTH_SETTINGS)) })
            }
            if (scanning) LinearProgressIndicator(Modifier.fillMaxWidth(), color = Nsc.Chakra)
        }
        Panel(title = "Perangkat") {
            if (found.isEmpty()) Text("Belum ada.", color = Nsc.TextDim)
            found.forEach { d ->
                Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.SpaceBetween) {
                    Column(Modifier.weight(1f)) {
                        Text(d.name)
                        Text("${d.address} • ${if (d.isGamepadClass) "periferal (kemungkinan gamepad)" else "lainnya"} • ${if (d.bonded) "terpasang" else "belum terpasang"}", color = Nsc.TextDim, style = MaterialTheme.typography.labelMedium)
                    }
                    if (!d.bonded) NscButton("Pair", { bt.pair(d.address)?.let { state.toast(it) } }, height = 40.dp)
                    else Text("Sambung ulang: nyalakan gamepad", color = Nsc.TextDim, style = MaterialTheme.typography.labelMedium)
                }
            }
            Text("Dialog pairing ditangani oleh sistem Android. Gamepad yang sudah terpasang tersambung kembali sendiri saat dinyalakan.", color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
        }
    }
}

@Composable
private fun InputTestPanel(state: AppState) {
    val input = state.services.input
    val snap by input.state.collectAsState()
    val axes by input.axes.collectAsState()
    val events by input.events.collectAsState()
    DisposableEffect(Unit) {
        state.activity.captureGamepad = true
        onDispose { state.activity.captureGamepad = false }
    }
    Row(Modifier.fillMaxSize(), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
        Column(Modifier.weight(0.5f).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            Panel(title = "Status gabungan (yang akan diterima game)") {
                KeyValue("Sumber", if (snap.source == InputSource.GAMEPAD) "Gamepad" else "Sentuh")
                KeyValue("Gerak", "x=%.2f  y=%.2f".format(snap.moveX, snap.moveY))
                Text("Aksi aktif:", color = Nsc.TextDim)
                Text(if (snap.pressed.isEmpty()) "—" else snap.pressed.joinToString { it.label }, color = Nsc.Chakra)
                Text("Selama layar ini terbuka, tombol gamepad tidak menggerakkan fokus UI. Tekan tombol Back sistem untuk keluar.", color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
            }
            Panel(title = "Analog") {
                axes.forEach { (k, v) ->
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Text(k, Modifier.width(56.dp))
                        Box(Modifier.weight(1f).height(10.dp).background(Nsc.PanelHi, RoundedCornerShape(5.dp))) {
                            Box(Modifier.fillMaxHeight().fillMaxWidth(((v + 1f) / 2f).coerceIn(0f, 1f)).background(Nsc.Orange, RoundedCornerShape(5.dp)))
                        }
                        Text(" %.2f".format(v), Modifier.width(56.dp))
                    }
                }
                if (axes.isEmpty()) Text("Gerakkan stik/trigger gamepad…", color = Nsc.TextDim)
            }
        }
        Panel(Modifier.weight(0.5f), title = "Log tombol") {
            Column(Modifier.verticalScroll(rememberScrollState())) {
                events.forEach { Text(it, style = MaterialTheme.typography.bodyMedium) }
                if (events.isEmpty()) Text("Tekan tombol gamepad…", color = Nsc.TextDim)
            }
        }
    }
}
