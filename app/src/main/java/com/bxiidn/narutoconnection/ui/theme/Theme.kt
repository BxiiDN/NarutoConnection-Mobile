package com.bxiidn.narutoconnection.ui.theme

import androidx.compose.material3.LocalContentColor
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Typography
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.DeviceFontFamilyName
import androidx.compose.ui.text.font.Font
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.sp

object Nsc {
    val Black = Color(0xFF08090B)
    val Rail = Color(0xFF131317)
    val Bar = Color(0xFF131317)
    val Line = Color(0xFF2C2D34)
    val Panel = Color(0xFF18191E)
    val PanelHi = Color(0xFF212228)
    val Orange = Color(0xFFFF6A1A)
    val OrangeDeep = Color(0xFFE0520A)
    val Red = Color(0xFFEE2428)
    /** Neutral accent for outlines and informational pills. */
    val Blue = Color(0xFF8E93A3)
    /** Light accent for focus rings and live values. */
    val Chakra = Color(0xFFFFB27A)
    val Text = Color(0xFFF4F4F6)
    val TextDim = Color(0xFFA3A4AC)
    val Ok = Color(0xFF4FC36B)
    val Warn = Color(0xFFFFC44D)
    val Bad = Color(0xFFFF5B55)

    val Fire = Brush.horizontalGradient(listOf(Orange, Red))
    /** Condensed system face: wordmark and big titles. Falls back to Roboto where the family is missing. */
    val Display = FontFamily(Font(DeviceFontFamilyName("sans-serif-condensed"), FontWeight.Bold))
}

private val scheme = darkColorScheme(
    primary = Nsc.Orange,
    onPrimary = Color.White,
    secondary = Nsc.OrangeDeep,
    onSecondary = Color.White,
    secondaryContainer = Nsc.Orange.copy(alpha = 0.28f),
    onSecondaryContainer = Nsc.Text,
    tertiary = Nsc.Chakra,
    background = Nsc.Black,
    onBackground = Nsc.Text,
    surface = Nsc.Panel,
    onSurface = Nsc.Text,
    surfaceVariant = Nsc.PanelHi,
    onSurfaceVariant = Nsc.TextDim,
    outline = Nsc.Line,
    error = Nsc.Bad,
)

private val type = Typography(
    headlineLarge = TextStyle(fontSize = 34.sp, fontWeight = FontWeight.Black, letterSpacing = 0.5.sp),
    headlineMedium = TextStyle(fontSize = 30.sp, fontWeight = FontWeight.Bold),
    titleLarge = TextStyle(fontSize = 21.sp, fontWeight = FontWeight.Bold),
    titleMedium = TextStyle(fontSize = 17.sp, fontWeight = FontWeight.SemiBold),
    bodyLarge = TextStyle(fontSize = 16.sp, lineHeight = 23.sp),
    bodyMedium = TextStyle(fontSize = 14.sp, lineHeight = 20.sp),
    labelLarge = TextStyle(fontSize = 15.sp, fontWeight = FontWeight.Medium),
    labelMedium = TextStyle(fontSize = 13.sp, fontWeight = FontWeight.Medium),
)

@Composable
fun NscTheme(content: @Composable () -> Unit) {
    MaterialTheme(colorScheme = scheme, typography = type) {
        // Screens draw directly on the dark backdrop, without a Surface that would set this.
        CompositionLocalProvider(LocalContentColor provides Nsc.Text, content = content)
    }
}
