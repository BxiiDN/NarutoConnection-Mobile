package com.bxiidn.narutoconnection.ui.screens

import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import com.bxiidn.narutoconnection.core.GraphicsDraft
import com.bxiidn.narutoconnection.ui.AppState
import com.bxiidn.narutoconnection.ui.components.ApplyBar
import com.bxiidn.narutoconnection.ui.components.Choice
import com.bxiidn.narutoconnection.ui.components.HLine
import com.bxiidn.narutoconnection.ui.components.ScreenFrame
import com.bxiidn.narutoconnection.ui.components.Segments
import com.bxiidn.narutoconnection.ui.components.SelectBox
import com.bxiidn.narutoconnection.ui.components.SliderRow
import com.bxiidn.narutoconnection.ui.components.ToggleRow
import com.bxiidn.narutoconnection.ui.theme.Nsc
import kotlin.math.roundToInt

private const val NOT_YET = "belum ada"

@Composable
fun GraphicsScreen(state: AppState) {
    val prefs = state.services.prefs
    var saved by remember { mutableStateOf(GraphicsDraft.load(prefs)) }
    var d by remember { mutableStateOf(saved) }
    ScreenFrame(footer = {
        ApplyBar(d != saved, { d = GraphicsDraft.DEFAULT.copy(aspect16x10 = d.aspect16x10) }, {
            d.save(prefs); saved = GraphicsDraft.load(prefs); d = saved
            state.toast("Disimpan. Dipakai saat engine atau penampil dibuka berikutnya.")
        })
    }) {
        Text("Graphics Settings", style = MaterialTheme.typography.headlineMedium)
        Spacer(Modifier.height(16.dp))
        Segments(GraphicsDraft.PRESETS.keys.toList() + GraphicsDraft.CUSTOM, d.presetName, { name ->
            GraphicsDraft.PRESETS[name]?.let { d = it.copy(aspect16x10 = d.aspect16x10) } ?: state.toast("Ubah salah satu pengaturan di bawah untuk membuat preset Custom.")
        })
        Spacer(Modifier.height(18.dp))
        Row(Modifier.weight(1f).fillMaxWidth()) {
            Column(Modifier.weight(1f).verticalScroll(rememberScrollState()).padding(bottom = 14.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                Section("A. Internal Resolution") {
                    val steps = (listOf(0.5f, 0.6f, 0.67f, 0.75f, 0.85f, 1f) + d.renderScale).distinctBy { (it * 100).roundToInt() }.sorted()
                    val sel = steps.first { (it * 100).roundToInt() == (d.renderScale * 100).roundToInt() }
                    SelectBox(steps.map { Choice(it, internalSizeText(d, it)) }, sel, { d = d.copy(renderScale = it) })
                    SliderRow("Internal Resolution Scale", "${(d.renderScale * 100).roundToInt()}%", d.renderScale, 0.5f..1f, steps = 9) {
                        d = d.copy(renderScale = (it * 20).roundToInt() / 20f)
                    }
                }
                HLine()
                Section("B. Aspect Ratio & Frame Rate") {
                    Row(horizontalArrangement = Arrangement.spacedBy(14.dp)) {
                        SelectBox(listOf(Choice(true, "16:10"), Choice(false, "Full screen")), d.aspect16x10, { d = d.copy(aspect16x10 = it) }, Modifier.weight(1f))
                        SelectBox(listOf(Choice(30, "30 FPS"), Choice(60, "60 FPS")), d.fpsCap, { d = d.copy(fpsCap = it) }, Modifier.weight(1f))
                    }
                }
                HLine()
                Section("C. Upscaling & Sharpening") {
                    SelectBox(listOf(Choice(0, "Bilinear"), Choice(1, "AMD FSR", NOT_YET)), 0, {})
                    SliderRow("Sharpening Strength", if (d.sharpen < 0.005f) "Off" else "${(d.sharpen * 100).roundToInt()}%", d.sharpen, 0f..1f, steps = 19) {
                        d = d.copy(sharpen = (it * 20).roundToInt() / 20f)
                    }
                }
            }
            Box(Modifier.padding(horizontal = 25.dp).width(1.dp).fillMaxHeight().background(Nsc.Line))
            Column(Modifier.weight(1f).verticalScroll(rememberScrollState()).padding(bottom = 14.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                Row(horizontalArrangement = Arrangement.spacedBy(14.dp)) {
                    Column(Modifier.weight(1f)) { Section("D. Texture Quality") {
                        SelectBox(listOf(Choice(0, "Low"), Choice(1, "Medium"), Choice(2, "High")), d.textureQuality, { d = d.copy(textureQuality = it) })
                    } }
                    Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(9.dp)) {
                        Text("Anisotropic Filtering", color = Nsc.TextDim, style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.Normal)
                        SelectBox(listOf(1, 2, 4, 8, 16).map { Choice(it, if (it == 1) "Off" else "${it}x") }, d.anisotropy, { d = d.copy(anisotropy = it) })
                    }
                }
                HLine()
                Section("E. Anti-Aliasing") {
                    SelectBox(listOf(Choice(false, "Off"), Choice(true, "FXAA")), d.fxaa, { d = d.copy(fxaa = it) })
                }
                HLine()
                Section("F. Effects") {
                    Row(horizontalArrangement = Arrangement.spacedBy(20.dp)) {
                        Labeled("Shadow Quality", Modifier.weight(1f)) {
                            SelectBox(listOf("Off", "Low", "Medium", "High").mapIndexed { i, s -> Choice(i, s) }, d.shadowQuality, { d = d.copy(shadowQuality = it) })
                        }
                        Labeled("Particle Effects", Modifier.weight(1f)) {
                            SelectBox(listOf("Low", "Medium", "High").mapIndexed { i, s -> Choice(i, s) }, d.effectsQuality, { d = d.copy(effectsQuality = it) })
                        }
                    }
                    val toggles: List<Pair<String, Boolean?>> = listOf("Bloom" to d.bloom) + GraphicsDraft.NOT_IMPLEMENTED.map { it to null }
                    toggles.chunked(2).forEach { pair ->
                        Row(horizontalArrangement = Arrangement.spacedBy(20.dp)) {
                            pair.forEach { (label, v) -> ToggleRow(label, v == true, Modifier.weight(1f), locked = v == null) { d = d.copy(bloom = it) } }
                            if (pair.size == 1) Spacer(Modifier.weight(1f))
                        }
                    }
                    Text("Opsi bergembok belum ada di renderer native, jadi belum bisa dinyalakan.", color = Nsc.TextDim, style = MaterialTheme.typography.labelMedium)
                }
            }
        }
    }
}

@Composable
private fun Section(title: String, content: @Composable ColumnScope.() -> Unit) = Column(verticalArrangement = Arrangement.spacedBy(9.dp)) {
    Text(title, style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.Bold)
    content()
}

@Composable
private fun Labeled(label: String, modifier: Modifier, content: @Composable () -> Unit) = Column(modifier, verticalArrangement = Arrangement.spacedBy(6.dp)) {
    Text(label, color = Nsc.TextDim, style = MaterialTheme.typography.labelLarge)
    content()
}
