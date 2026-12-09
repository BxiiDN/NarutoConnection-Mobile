package com.bxiidn.narutoconnection.ui

import androidx.activity.compose.BackHandler
import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.slideInHorizontally
import androidx.compose.animation.togetherWith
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
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.SnackbarHost
import androidx.compose.material3.SnackbarHostState
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.focus.onFocusChanged
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import com.bxiidn.narutoconnection.MainActivity
import com.bxiidn.narutoconnection.core.Services
import com.bxiidn.narutoconnection.scan.ScanProgress
import com.bxiidn.narutoconnection.ui.components.ChakraBackground
import com.bxiidn.narutoconnection.ui.screens.ControlsScreen
import com.bxiidn.narutoconnection.ui.screens.DiagnosticsScreen
import com.bxiidn.narutoconnection.ui.screens.DriverScreen
import com.bxiidn.narutoconnection.ui.screens.GraphicsScreen
import com.bxiidn.narutoconnection.ui.screens.HomeScreen
import com.bxiidn.narutoconnection.ui.screens.ModsScreen
import com.bxiidn.narutoconnection.ui.screens.SaveScreen
import com.bxiidn.narutoconnection.ui.screens.SetupScreen
import com.bxiidn.narutoconnection.ui.theme.Nsc
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import org.json.JSONObject

enum class Dest(val label: String, val glyph: String) {
    HOME("Beranda", "◆"),
    SETUP("Folder Game", "▣"),
    GRAPHICS("Grafis", "◐"),
    CONTROLS("Kontrol", "✚"),
    SAVES("Save", "▤"),
    MODS("Mods", "✦"),
    DRIVER("Driver", "⬡"),
    DIAGNOSTICS("Diagnostik", "≡"),
}

/** UI-wide state shared between screens. */
class AppState(val services: Services, val activity: MainActivity, private val scope: CoroutineScope) {
    var dest by mutableStateOf(Dest.HOME)
    var report by mutableStateOf<JSONObject?>(services.scanner.loadLatest())
    var progress by mutableStateOf<ScanProgress?>(null)
    var scanJob: Job? = null
    val snackbar = SnackbarHostState()

    fun toast(msg: String) { scope.launch { snackbar.showSnackbar(msg) } }

    fun startScan(full: Boolean) {
        val tree = services.prefs.gameTreeUri ?: run { toast("Pilih folder NSConnection dulu."); return }
        if (scanJob?.isActive == true) return
        scanJob = scope.launch {
            try {
                val r = withContext(Dispatchers.IO) {
                    services.scanner.scan(android.net.Uri.parse(tree), full) { p -> progress = p }
                }
                report = r
                services.prefs.lastScanAt = System.currentTimeMillis()
                toast(if (r.optBoolean("ready")) "Scan selesai: siap." else "Scan selesai: belum siap (lihat alasan).")
            } catch (t: kotlinx.coroutines.CancellationException) {
                toast("Scan dibatalkan.")
            } catch (t: Throwable) {
                com.bxiidn.narutoconnection.core.AppLog.e("Scan", "scan failed", t)
                toast("Scan gagal: ${t.message}")
            } finally {
                progress = null
            }
        }
    }

    fun cancelScan() { scanJob?.cancel() }

    fun launch(block: suspend CoroutineScope.() -> Unit) = scope.launch(block = block)
}

@Composable
fun NscApp(services: Services, activity: MainActivity) {
    val scope = rememberCoroutineScope()
    val state = remember { AppState(services, activity, scope) }
    BackHandler(enabled = state.dest != Dest.HOME) { state.dest = Dest.HOME }
    LaunchedEffect(Unit) {
        if (services.prefs.gameTreeUri == null) state.dest = Dest.SETUP
    }
    Box(Modifier.fillMaxSize().background(Nsc.Black)) {
        ChakraBackground()
        Row(Modifier.fillMaxSize()) {
            NavRail(state)
            Box(Modifier.fillMaxSize().padding(start = 8.dp, end = 20.dp, top = 16.dp, bottom = 12.dp)) {
                AnimatedContent(
                    targetState = state.dest,
                    transitionSpec = { (fadeIn() + slideInHorizontally { it / 12 }) togetherWith fadeOut() },
                    label = "dest",
                ) { d ->
                    when (d) {
                        Dest.HOME -> HomeScreen(state)
                        Dest.SETUP -> SetupScreen(state)
                        Dest.GRAPHICS -> GraphicsScreen(state)
                        Dest.CONTROLS -> ControlsScreen(state)
                        Dest.SAVES -> SaveScreen(state)
                        Dest.MODS -> ModsScreen(state)
                        Dest.DRIVER -> DriverScreen(state)
                        Dest.DIAGNOSTICS -> DiagnosticsScreen(state)
                    }
                }
            }
        }
        SnackbarHost(state.snackbar, Modifier.align(Alignment.BottomCenter).padding(16.dp))
    }
}

@Composable
private fun NavRail(state: AppState) {
    Column(
        Modifier.fillMaxHeight().width(150.dp).background(Nsc.Panel.copy(alpha = 0.85f)).padding(vertical = 14.dp, horizontal = 8.dp),
        verticalArrangement = Arrangement.spacedBy(4.dp),
    ) {
        Text("STORM\nCONNECTIONS", color = Nsc.Orange, fontWeight = FontWeight.Black, style = MaterialTheme.typography.labelLarge,
            modifier = Modifier.padding(start = 8.dp, bottom = 10.dp))
        Dest.entries.forEach { d -> RailItem(d, state.dest == d) { state.dest = d } }
    }
}

@Composable
private fun RailItem(d: Dest, selected: Boolean, onClick: () -> Unit) {
    var focused by remember { mutableStateOf(false) }
    val bg = when {
        selected -> Nsc.Orange.copy(alpha = 0.18f)
        focused -> Nsc.Blue.copy(alpha = 0.18f)
        else -> androidx.compose.ui.graphics.Color.Transparent
    }
    Row(
        Modifier.fillMaxWidth().height(46.dp)
            .background(bg, RoundedCornerShape(12.dp))
            .then(if (focused) Modifier.border(2.dp, Nsc.Chakra, RoundedCornerShape(12.dp)) else Modifier)
            .onFocusChanged { focused = it.isFocused }
            .selectable(selected = selected, role = Role.Tab, onClick = onClick)
            .padding(horizontal = 10.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Text(d.glyph, color = if (selected) Nsc.Orange else Nsc.Chakra, fontWeight = FontWeight.Bold)
        Spacer(Modifier.width(10.dp))
        Text(d.label, color = if (selected) Nsc.Text else Nsc.TextDim, style = MaterialTheme.typography.labelLarge)
    }
}
