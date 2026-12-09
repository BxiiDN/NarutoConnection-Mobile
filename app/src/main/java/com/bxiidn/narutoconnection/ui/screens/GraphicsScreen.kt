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
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import com.bxiidn.narutoconnection.core.FileUtil
import com.bxiidn.narutoconnection.core.GraphicsCatalog
import com.bxiidn.narutoconnection.ui.AppState
import com.bxiidn.narutoconnection.ui.components.Level
import com.bxiidn.narutoconnection.ui.components.Panel
import com.bxiidn.narutoconnection.ui.components.ScreenTitle
import com.bxiidn.narutoconnection.ui.components.StatusPill
import com.bxiidn.narutoconnection.ui.theme.Nsc

@Composable
fun GraphicsScreen(state: AppState) {
    var profile by remember { mutableStateOf("Seimbang") }
    val shaderBytes = remember { state.services.paths.shaderCache.walkTopDown().filter { it.isFile }.sumOf { it.length() } }
    Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(14.dp)) {
        ScreenTitle("Grafis", "Setiap opsi hanya aktif bila terhubung ke implementasi nyata di renderer.")
        Panel(title = "Status renderer") {
            StatusPill("Renderer game ARM64: tidak tersedia", Level.BAD)
            Text(
                "Pengaturan di bawah adalah rancangan profil untuk renderer game. Semuanya terkunci karena kode game (NSUNSC.exe, x86-64 + Direct3D) belum memiliki modul ARM64. " +
                    "Rasio asli 16:9 menjadi default; 16:10 tanpa peregangan baru dibuka setelah kamera dan HUD terbukti mendukung. " +
                    "FPS tinggi tidak ditawarkan sebelum diuji dan sebelum terbukti tidak mempercepat simulasi, animasi, atau timer pertandingan.",
                style = MaterialTheme.typography.bodyMedium, color = Nsc.TextDim,
            )
            Text("Shader cache (terpisah): ${state.services.paths.shaderCache.absolutePath} — ${FileUtil.human(shaderBytes)}", style = MaterialTheme.typography.bodyMedium, color = Nsc.TextDim)
        }
        Panel(title = "Profil (pratinjau)") {
            Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                listOf("Hemat", "Seimbang", "Kualitas").forEach { p ->
                    FilterChip(selected = profile == p, onClick = { profile = p }, label = { Text(p) })
                }
            }
        }
        Panel(title = "Opsi") {
            GraphicsCatalog.options.forEach { o ->
                val v = when (profile) { "Hemat" -> o.hemat; "Kualitas" -> o.kualitas; else -> o.seimbang }
                Column(
                    Modifier.fillMaxWidth().background(Nsc.PanelHi.copy(alpha = 0.6f), RoundedCornerShape(10.dp)).padding(10.dp),
                ) {
                    Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.SpaceBetween) {
                        Text(o.label, style = MaterialTheme.typography.titleMedium)
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
                            Text("$profile: $v", color = Nsc.TextDim)
                            StatusPill(if (o.available) "Aktif" else "Terkunci", if (o.available) Level.OK else Level.WARN)
                        }
                    }
                    Text("Pilihan: ${o.choices.joinToString(" / ")}", color = Nsc.TextDim, style = MaterialTheme.typography.bodyMedium)
                    if (!o.available) Text(o.reason, color = Nsc.Warn, style = MaterialTheme.typography.bodyMedium)
                }
            }
        }
    }
}
