package com.bxiidn.narutoconnection.core

import java.io.File
import java.io.InputStream
import java.io.OutputStream
import java.security.MessageDigest
import java.util.zip.ZipEntry
import java.util.zip.ZipInputStream
import java.util.zip.ZipOutputStream

object FileUtil {
    fun sha256(input: InputStream, onBytes: (Long) -> Unit = {}): String {
        val md = MessageDigest.getInstance("SHA-256")
        val buf = ByteArray(1 shl 20)
        var total = 0L
        input.use { s ->
            while (true) {
                val n = s.read(buf)
                if (n < 0) break
                md.update(buf, 0, n)
                total += n
                onBytes(total)
            }
        }
        return md.digest().joinToString("") { "%02x".format(it) }
    }

    fun sha256(f: File): String = sha256(f.inputStream())

    fun copy(input: InputStream, out: OutputStream) {
        input.use { i -> out.use { o -> i.copyTo(o, 1 shl 16) } }
    }

    /** Extracts a zip safely (rejects path traversal). Returns relative paths written. */
    fun unzip(input: InputStream, dest: File, maxBytes: Long = 4L shl 30): List<String> {
        val written = ArrayList<String>()
        val canonDest = dest.canonicalPath + File.separator
        var total = 0L
        ZipInputStream(input).use { zis ->
            while (true) {
                val e: ZipEntry = zis.nextEntry ?: break
                val name = e.name.replace('\\', '/')
                val out = File(dest, name)
                if (!out.canonicalPath.startsWith(canonDest)) throw SecurityException("Entri zip di luar folder tujuan: $name")
                if (e.isDirectory) {
                    out.mkdirs()
                } else {
                    out.parentFile?.mkdirs()
                    out.outputStream().use { o ->
                        val buf = ByteArray(1 shl 16)
                        while (true) {
                            val n = zis.read(buf)
                            if (n < 0) break
                            total += n
                            if (total > maxBytes) throw IllegalStateException("Arsip melebihi batas ukuran.")
                            o.write(buf, 0, n)
                        }
                    }
                    written += name
                }
            }
        }
        return written
    }

    fun zipDir(dir: File, out: OutputStream, prefix: String = "") {
        ZipOutputStream(out).use { zos ->
            dir.walkTopDown().filter { it.isFile }.forEach { f ->
                val rel = prefix + f.relativeTo(dir).path.replace(File.separatorChar, '/')
                zos.putNextEntry(ZipEntry(rel))
                f.inputStream().use { it.copyTo(zos) }
                zos.closeEntry()
            }
        }
    }

    fun human(bytes: Long): String {
        if (bytes < 1024) return "$bytes B"
        val units = arrayOf("KiB", "MiB", "GiB", "TiB")
        var v = bytes.toDouble() / 1024
        var i = 0
        while (v >= 1024 && i < units.size - 1) { v /= 1024; i++ }
        return "%.1f %s".format(v, units[i])
    }
}
