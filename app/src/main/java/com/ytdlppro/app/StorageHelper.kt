package com.ytdlppro.app

import android.content.ContentValues
import android.content.Context
import android.media.MediaScannerConnection
import android.os.Build
import android.os.Environment
import android.provider.MediaStore
import android.webkit.MimeTypeMap
import androidx.core.content.FileProvider
import java.io.File
import java.io.IOException

/**
 * yt-dlp يكتب في مجلد مؤقت خاص بالتطبيق، ثم تُنقل الملفات الناتجة إلى
 * مجلد التنزيلات العام: عبر MediaStore على أندرويد 10+، وعبر الملفات المباشرة قبل ذلك.
 */
object StorageHelper {
    data class Saved(val name: String, val uri: String)

    private val TEMP_SUFFIXES = listOf(".part", ".ytdl", ".temp", ".tmp")

    fun workDir(context: Context, taskId: Int): File {
        val base = context.getExternalFilesDir(null) ?: context.filesDir
        return File(base, "downloads/task_$taskId")
    }

    private fun isTemp(f: File): Boolean {
        val n = f.name.lowercase()
        return n.startsWith(".") || TEMP_SUFFIXES.any { n.endsWith(it) } || n.contains(".part-")
    }

    fun publish(context: Context, dir: File, isAudio: Boolean, baseFolder: String): List<Saved> {
        val files = dir.listFiles()?.filter { it.isFile && !isTemp(it) }.orEmpty()
        val sub = if (isAudio) "$baseFolder/Music" else "$baseFolder/Videos"
        return files.map { copyToDownloads(context, it, sub) }
    }

    private fun copyToDownloads(context: Context, src: File, sub: String): Saved {
        val mime = MimeTypeMap.getSingleton()
            .getMimeTypeFromExtension(src.extension.lowercase()) ?: "application/octet-stream"

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            val resolver = context.contentResolver
            val values = ContentValues().apply {
                put(MediaStore.MediaColumns.DISPLAY_NAME, src.name)
                put(MediaStore.MediaColumns.MIME_TYPE, mime)
                put(MediaStore.MediaColumns.RELATIVE_PATH, "${Environment.DIRECTORY_DOWNLOADS}/$sub")
                put(MediaStore.MediaColumns.IS_PENDING, 1)
            }
            val uri = resolver.insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, values)
                ?: throw IOException("تعذر إنشاء الملف في التنزيلات")
            try {
                val out = resolver.openOutputStream(uri)
                    ?: throw IOException("تعذر فتح الملف للكتابة")
                out.use { o -> src.inputStream().use { it.copyTo(o, 256 * 1024) } }
                val done = ContentValues().apply { put(MediaStore.MediaColumns.IS_PENDING, 0) }
                resolver.update(uri, done, null, null)
            } catch (e: Exception) {
                resolver.delete(uri, null, null)
                throw e
            }
            return Saved(src.name, uri.toString())
        }

        // أندرويد 9 وما دون: يحتاج إذن WRITE_EXTERNAL_STORAGE (يُطلب عند التشغيل)
        val dstDir = File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS), sub)
        if (!dstDir.exists() && !dstDir.mkdirs()) throw IOException("تعذر إنشاء المجلد: ${dstDir.path}")
        var target = File(dstDir, src.name)
        var n = 1
        while (target.exists()) {
            target = File(dstDir, "${src.nameWithoutExtension} ($n).${src.extension}")
            n++
        }
        src.copyTo(target)
        MediaScannerConnection.scanFile(context, arrayOf(target.absolutePath), arrayOf(mime), null)
        val shared = FileProvider.getUriForFile(context, "${context.packageName}.fileprovider", target)
        return Saved(target.name, shared.toString())
    }
}
