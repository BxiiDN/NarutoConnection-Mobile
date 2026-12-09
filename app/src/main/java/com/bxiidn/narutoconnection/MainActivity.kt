package com.bxiidn.narutoconnection

import android.os.Bundle
import android.view.KeyEvent
import android.view.MotionEvent
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import com.bxiidn.narutoconnection.core.AppLog
import com.bxiidn.narutoconnection.core.NscApplication
import com.bxiidn.narutoconnection.core.Services
import com.bxiidn.narutoconnection.ui.NscApp
import com.bxiidn.narutoconnection.ui.theme.NscTheme

class MainActivity : ComponentActivity() {
    private lateinit var services: Services

    /** Set by the input-test screen: while true, gamepad keys are consumed instead of moving UI focus. */
    var captureGamepad = false

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        services = (application as NscApplication).services
        WindowCompat.setDecorFitsSystemWindows(window, false)
        WindowInsetsControllerCompat(window, window.decorView).apply {
            hide(WindowInsetsCompat.Type.systemBars())
            systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
        }
        setContent { NscTheme { NscApp(services, this) } }
    }

    override fun onResume() {
        super.onResume()
        services.input.start()
        AppLog.i("Lifecycle", "resume")
    }

    override fun onPause() {
        services.input.stop()
        AppLog.i("Lifecycle", "pause (background)")
        super.onPause()
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        val consumed = services.input.onKey(event)
        if (services.input.captureFor != null && services.input.isPadEvent(event)) return true
        if (captureGamepad && consumed) return true
        return super.dispatchKeyEvent(event)
    }

    override fun dispatchGenericMotionEvent(ev: MotionEvent): Boolean {
        services.input.onMotion(ev)
        return super.dispatchGenericMotionEvent(ev)
    }
}
