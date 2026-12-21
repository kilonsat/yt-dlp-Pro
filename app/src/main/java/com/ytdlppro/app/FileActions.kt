package com.ytdlppro.app

import android.content.ActivityNotFoundException
import android.content.Context
import android.content.Intent
import android.net.Uri
import android.webkit.MimeTypeMap

/** فتح الملفات المنزَّلة ومشاركتها وحذفها عبر الـ Uri المحفوظ في العنصر. */
object FileActions {
    private fun mimeFor(name: String): String =
        MimeTypeMap.getSingleton()
            .getMimeTypeFromExtension(name.substringAfterLast('.', "").lowercase()) ?: "*/*"

    /** يعيد رسالة خطأ بالعربية، أو null عند النجاح. */
    fun open(context: Context, item: QueueItem): String? {
        if (item.outputUri.isEmpty()) return "الملف غير متاح"
        val intent = Intent(Intent.ACTION_VIEW)
            .setDataAndType(Uri.parse(item.outputUri), mimeFor(item.outputName))
            .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_ACTIVITY_NEW_TASK)
        return try {
            context.startActivity(intent)
            null
        } catch (_: ActivityNotFoundException) {
            "لا يوجد تطبيق لفتح هذا الملف"
        } catch (_: Exception) {
            "تعذر فتح الملف (ربما حُذف من الجهاز)"
        }
    }

    fun share(context: Context, item: QueueItem): String? {
        if (item.outputUri.isEmpty()) return "الملف غير متاح"
        val send = Intent(Intent.ACTION_SEND)
            .setType(mimeFor(item.outputName))
            .putExtra(Intent.EXTRA_STREAM, Uri.parse(item.outputUri))
            .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
        return try {
            context.startActivity(
                Intent.createChooser(send, "مشاركة").addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
            )
            null
        } catch (_: Exception) {
            "تعذرت المشاركة"
        }
    }

    fun delete(context: Context, uriString: String): Boolean = try {
        context.contentResolver.delete(Uri.parse(uriString), null, null) > 0
    } catch (_: Exception) {
        false
    }
}
