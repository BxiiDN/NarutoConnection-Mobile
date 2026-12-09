package com.bxiidn.narutoconnection.ui.theme

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Typography
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.sp

object Nsc {
    val Black = Color(0xFF07070B)
    val Panel = Color(0xFF12131A)
    val PanelHi = Color(0xFF1B1D27)
    val Orange = Color(0xFFFF7A1A)
    val OrangeDeep = Color(0xFFE0520A)
    val Blue = Color(0xFF2E8BFF)
    val Chakra = Color(0xFF5CE1FF)
    val Text = Color(0xFFF2F4F8)
    val TextDim = Color(0xFFA9B0C0)
    val Ok = Color(0xFF3DDC84)
    val Warn = Color(0xFFFFC44D)
    val Bad = Color(0xFFFF5470)
}

private val scheme = darkColorScheme(
    primary = Nsc.Orange,
    onPrimary = Color.Black,
    secondary = Nsc.Blue,
    onSecondary = Color.White,
    tertiary = Nsc.Chakra,
    background = Nsc.Black,
    onBackground = Nsc.Text,
    surface = Nsc.Panel,
    onSurface = Nsc.Text,
    surfaceVariant = Nsc.PanelHi,
    onSurfaceVariant = Nsc.TextDim,
    error = Nsc.Bad,
)

private val type = Typography(
    headlineLarge = TextStyle(fontSize = 34.sp, fontWeight = FontWeight.Black, letterSpacing = 0.5.sp),
    headlineMedium = TextStyle(fontSize = 26.sp, fontWeight = FontWeight.ExtraBold),
    titleLarge = TextStyle(fontSize = 21.sp, fontWeight = FontWeight.Bold),
    titleMedium = TextStyle(fontSize = 17.sp, fontWeight = FontWeight.SemiBold),
    bodyLarge = TextStyle(fontSize = 16.sp, lineHeight = 23.sp),
    bodyMedium = TextStyle(fontSize = 14.sp, lineHeight = 20.sp),
    labelLarge = TextStyle(fontSize = 15.sp, fontWeight = FontWeight.SemiBold),
    labelMedium = TextStyle(fontSize = 13.sp, fontWeight = FontWeight.Medium),
)

@Composable
fun NscTheme(content: @Composable () -> Unit) {
    MaterialTheme(colorScheme = scheme, typography = type, content = content)
}
