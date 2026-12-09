package com.bxiidn.narutoconnection.core

import android.util.Log
import java.io.File
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

/** Small file logger: logs/app.log, rotated at 2 MiB. Exported from Diagnostik. */
object AppLog {
    private var file: File? = null
    private val fmt = SimpleDateFormat("yyyy-MM-dd HH:mm:ss.SSS", Locale.US)

    fun init(logDir: File) {
        file = File(logDir, "app.log")
    }

    @Synchronized
    fun i(tag: String, msg: String) = write("I", tag, msg, null)

    @Synchronized
    fun w(tag: String, msg: String, t: Throwable? = null) = write("W", tag, msg, t)

    @Synchronized
    fun e(tag: String, msg: String, t: Throwable? = null) = write("E", tag, msg, t)

    private fun write(level: String, tag: String, msg: String, t: Throwable?) {
        when (level) {
            "E" -> Log.e(tag, msg, t)
            "W" -> Log.w(tag, msg, t)
            else -> Log.i(tag, msg)
        }
        val f = file ?: return
        try {
            if (f.length() > 2L * 1024 * 1024) {
                val old = File(f.parentFile, "app.1.log")
                old.delete()
                f.renameTo(old)
            }
            val line = buildString {
                append(fmt.format(Date())).append(' ').append(level).append('/').append(tag).append(": ").append(msg)
                if (t != null) append('\n').append(Log.getStackTraceString(t))
                append('\n')
            }
            f.appendText(line)
        } catch (_: Throwable) {
        }
    }
}
