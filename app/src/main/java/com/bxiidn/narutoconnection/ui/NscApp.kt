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
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Icon
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.unit.sp
import com.bxiidn.narutoconnection.ui.components.EmberBackground
import com.bxiidn.narutoconnection.ui.components.NscIcons
import com.bxiidn.narutoconnection.ui.screens.SettingsScreen
import com.bxiidn.narutoconnection.ui.screens.SettingsTab
import androidx.compose.foundation.selection.selectable
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.SnackbarHost
import androidx.compose.material3.SnackbarHostState
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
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
import com.bxiidn.narutoconnection.ui.screens.ControlsScreen
import com.bxiidn.narutoconnection.ui.screens.GraphicsScreen
import com.bxiidn.narutoconnection.ui.screens.HomeScreen
import com.bxiidn.narutoconnection.ui.screens.SaveScreen
import com.bxiidn.narutoconnection.ui.screens.SetupScreen
import com.bxiidn.narutoconnection.ui.theme.Nsc
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import org.json.JSONObject

enum class Dest(val label: String, val icon: ImageVector) {
    HOME("Home", NscIcons.Home),
    FILES("Game Files", NscIcons.Folder),
    GRAPHICS("Graphics", NscIcons.Graphics),
    CONTROLS("Controls", NscIcons.Pad),
    SAVES("Saves", NscIcons.Save),
    SETTINGS("Settings", NscIcons.Settings),
}

/** UI-wide state shared between screens. */
class AppState(val services: Services, val activity: MainActivity, private val scope: CoroutineScope) {
    var dest by mutableStateOf(Dest.HOME)
    var settingsTab by mutableStateOf(SettingsTab.GPU)
    /** Bumped when the launcher look (background picture, animation) changes. */
    var lookVersion by mutableIntStateOf(0)
    var report by mutableStateOf<JSONObject?>(services.scanner.loadLatest())
    var progress by mutableStateOf<ScanProgress?>(null)
    var scanJob: Job? = null
    val snackbar = SnackbarHostState()

    fun toast(msg: String) { scope.launch { snackbar.showSnackbar(msg) } }

    fun startScan(full: Boolean) {
        val tree = services.prefs.gameTreeUri ?: run { toast("Pilih folder game dulu di Game Files."); return }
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

    fun openSettings(tab: SettingsTab) { settingsTab = tab; dest = Dest.SETTINGS }

    fun cancelScan() { scanJob?.cancel() }

    fun launch(block: suspend CoroutineScope.() -> Unit) = scope.launch(block = block)
}

@Composable
fun NscApp(services: Services, activity: MainActivity) {
    val scope = rememberCoroutineScope()
    val state = remember { AppState(services, activity, scope) }
    BackHandler(enabled = state.dest != Dest.HOME) { state.dest = Dest.HOME }
    Box(Modifier.fillMaxSize().background(Nsc.Black)) {
        val animate = remember(state.lookVersion) { services.prefs.animateBackground }
        EmberBackground(animate)
        Row(Modifier.fillMaxSize()) {
            NavRail(state)
            Box(Modifier.width(1.dp).fillMaxHeight().background(Nsc.Line))
            AnimatedContent(
                targetState = state.dest, modifier = Modifier.fillMaxSize(),
                transitionSpec = { (fadeIn() + slideInHorizontally { it / 24 }) togetherWith fadeOut() },
                label = "dest",
            ) { d ->
                when (d) {
                    Dest.HOME -> HomeScreen(state)
                    Dest.FILES -> SetupScreen(state)
                    Dest.GRAPHICS -> GraphicsScreen(state)
                    Dest.CONTROLS -> ControlsScreen(state)
                    Dest.SAVES -> SaveScreen(state)
                    Dest.SETTINGS -> SettingsScreen(state)
                }
            }
        }
        SnackbarHost(state.snackbar, Modifier.align(Alignment.BottomCenter).padding(bottom = 72.dp))
    }
}

@Composable
private fun NavRail(state: AppState) {
    Column(Modifier.fillMaxHeight().width(214.dp).background(Nsc.Rail.copy(alpha = 0.96f))) {
        Column(Modifier.padding(start = 32.dp, top = 34.dp, bottom = 40.dp)) {
            val st = TextStyle(fontFamily = Nsc.Display, fontSize = 26.sp, lineHeight = 29.sp, fontWeight = FontWeight.Bold)
            Text("NARUTO", color = Nsc.Orange, style = st)
            Text("CONNECTION", color = Nsc.Text, style = st)
            Text("MOBILE", color = Nsc.Text, style = st)
        }
        Column(Modifier.weight(1f).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(6.dp)) {
            Dest.entries.forEach { d -> RailItem(d, state.dest == d) { state.dest = d } }
        }
    }
}

@Composable
private fun RailItem(d: Dest, selected: Boolean, onClick: () -> Unit) {
    var focused by remember { mutableStateOf(false) }
    val fg = if (selected) Nsc.Orange else Nsc.TextDim
    Row(
        Modifier.fillMaxWidth().height(53.dp).testTag("nav_${d.name}")
            .background(if (selected) Brush.horizontalGradient(listOf(Nsc.Orange.copy(alpha = 0.24f), Color.Transparent)) else SolidColor(Color.Transparent))
            .drawBehind { if (selected) drawRect(Nsc.Orange, size = Size(5.dp.toPx(), size.height)) }
            .then(if (focused) Modifier.border(2.dp, Nsc.Chakra) else Modifier)
            .onFocusChanged { focused = it.isFocused }
            .selectable(selected = selected, role = Role.Tab, onClick = onClick)
            .padding(start = 32.dp, end = 10.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Icon(d.icon, null, Modifier.size(25.dp), tint = fg)
        Spacer(Modifier.width(13.dp))
        Text(d.label, color = fg, style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.Normal)
    }
}
