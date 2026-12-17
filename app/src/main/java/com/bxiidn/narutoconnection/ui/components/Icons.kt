package com.bxiidn.narutoconnection.ui.components

import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.StrokeJoin
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.graphics.vector.addPathNodes
import androidx.compose.ui.unit.dp

/** Line icons drawn for this launcher (24x24 grid, 1.7 stroke). No external icon set is used. */
object NscIcons {
    private fun line(name: String, vararg paths: String, fill: Boolean = false): ImageVector =
        ImageVector.Builder(name, 24.dp, 24.dp, 24f, 24f).apply {
            paths.forEach {
                addPath(
                    addPathNodes(it), fill = if (fill) SolidColor(Color.White) else null,
                    stroke = if (fill) null else SolidColor(Color.White), strokeLineWidth = 1.7f,
                    strokeLineCap = StrokeCap.Round, strokeLineJoin = StrokeJoin.Round,
                )
            }
        }.build()

    val Home = line("home", "M3.5 10.5 L12 3.5 L20.5 10.5 V20.5 H3.5 Z", "M9.5 20.5 V14 H14.5 V20.5")
    val Folder = line("folder", "M3 19.5 V5 H9.5 L11.5 7.5 H21 V19.5 Z", "M3 11 H21")
    val Graphics = line("graphics", "M3 4.5 H21 V19.5 H3 Z", "M3 17 L9 11.5 L13 15 L16 12.5 L21 16.5", "M15 8.5 H17.5")
    val Pad = line("pad", "M7 6.5 H17 C20 6.5 21.5 12 21.5 16 C21.5 19 18.5 19 17 16.5 L16 15 H8 L7 16.5 C5.5 19 2.5 19 2.5 16 C2.5 12 4 6.5 7 6.5 Z",
        "M8 9 V12.5", "M6.2 10.75 H9.8", "M15.2 12 H15.3", "M17.2 9.6 H17.3")
    val Save = line("save", "M4 4 H16 L20 8 V20 H4 Z", "M8 4 V9 H14.5 V4", "M7.5 20 V13.5 H16.5 V20")
    val Settings = line("settings", "M4 7 H13", "M18 7 H20", "M4 12 H6", "M11 12 H20", "M4 17 H12", "M17 17 H20",
        "M13.2 7 A2.3 2.3 0 1 0 17.8 7 A2.3 2.3 0 1 0 13.2 7", "M6.2 12 A2.3 2.3 0 1 0 10.8 12 A2.3 2.3 0 1 0 6.2 12",
        "M12.2 17 A2.3 2.3 0 1 0 16.8 17 A2.3 2.3 0 1 0 12.2 17")
    val Import = line("import", "M12 3.5 V14.5", "M7.5 10.5 L12 15 L16.5 10.5", "M4 16 V20.5 H20 V16")
    val Export = line("export", "M12 15 V4", "M7.5 8 L12 3.5 L16.5 8", "M4 16 V20.5 H20 V16")
    val Down = line("down", "M6 9.5 L12 15.5 L18 9.5")
    val Check = line("check", "M4.5 12.5 L10 18 L19.5 7")
    val Lock = line("lock", "M5.5 11 H18.5 V20.5 H5.5 Z", "M8.5 11 V8 C8.5 3.2 15.5 3.2 15.5 8 V11")
    val Play = line("play", "M6.5 4 L20 12 L6.5 20 Z", fill = true)
}
