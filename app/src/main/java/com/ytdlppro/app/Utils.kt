package com.ytdlppro.app

import android.content.Context
import android.net.ConnectivityManager
import android.net.NetworkCapabilities
import java.util.Locale

const val DEFAULT_SUB_LANGS = "ar.*,en.*"

private val URL_IN_TEXT = Regex("https?://\\S+", RegexOption.IGNORE_CASE)
private val HTTP_URL = Regex("^https?://\\S+$", RegexOption.IGNORE_CASE)
private val LANGS_REGEX = Regex("^[A-Za-z0-9.*,_-]+$")

/** يستخرج أول رابط من نص مشترك (مثل: "عنوان الفيديو https://...") وينظّف علامات الترقيم الطرفية. */
fun extractUrl(text: String): String? =
    URL_IN_TEXT.find(text)?.value?.trimEnd('.', ',', ')', ']', '>', '"', '\'')

fun isHttpUrl(s: String): Boolean = HTTP_URL.matches(s.trim())

fun formatDuration(seconds: Long): String {
    if (seconds <= 0L) return ""
    val h = seconds / 3600
    val m = (seconds % 3600) / 60
    val s = seconds % 60
    return if (h > 0) String.format(Locale.US, "%d:%02d:%02d", h, m, s)
    else String.format(Locale.US, "%d:%02d", m, s)
}

fun formatSize(bytes: Long): String {
    if (bytes <= 0L) return ""
    val mb = bytes / (1024.0 * 1024.0)
    return if (mb >= 1024) String.format(Locale.US, "%.1f GB", mb / 1024.0)
    else String.format(Locale.US, "%d MB", mb.toLong().coerceAtLeast(1L))
}

/** اسم مجلد آمن داخل التنزيلات: بلا فواصل مسار أو رموز ممنوعة. */
fun sanitizeFolder(raw: String): String {
    val cleaned = raw.replace(Regex("[\\\\/:*?\"<>|]"), "").replace("..", "").trim().trim('.')
    return cleaned.ifEmpty { "YtDlpPro" }.take(40)
}

fun sanitizeLangs(raw: String): String {
    val t = raw.trim().replace(" ", "")
    return if (t.isNotEmpty() && LANGS_REGEX.matches(t)) t else DEFAULT_SUB_LANGS
}

/** "1-3,5" -> {1,2,3,5} */
fun parseItemRanges(csv: String): Set<Int> {
    val out = mutableSetOf<Int>()
    for (part in csv.split(',')) {
        val p = part.trim()
        if (p.isEmpty()) continue
        if ('-' in p) {
            val a = p.substringBefore('-').toIntOrNull()
            val b = p.substringAfter('-').toIntOrNull()
            if (a != null && b != null && b >= a && b - a < 5000) for (i in a..b) out.add(i)
        } else {
            p.toIntOrNull()?.let { out.add(it) }
        }
    }
    return out
}

/** {1,2,3,5} -> "1-3,5" */
fun toItemRanges(items: Set<Int>): String {
    val sorted = items.sorted()
    if (sorted.isEmpty()) return ""
    val parts = mutableListOf<String>()
    var start = sorted.first()
    var prev = start
    for (n in sorted.drop(1)) {
        if (n == prev + 1) {
            prev = n
        } else {
            parts.add(if (start == prev) "$start" else "$start-$prev")
            start = n
            prev = n
        }
    }
    parts.add(if (start == prev) "$start" else "$start-$prev")
    return parts.joinToString(",")
}

/** هل الشبكة الحالية غير محدودة (Wi-Fi عادةً)؟ */
fun isUnmetered(context: Context): Boolean {
    val cm = context.getSystemService(Context.CONNECTIVITY_SERVICE) as? ConnectivityManager ?: return true
    val net = cm.activeNetwork ?: return false
    val caps = cm.getNetworkCapabilities(net) ?: return false
    return caps.hasCapability(NetworkCapabilities.NET_CAPABILITY_NOT_METERED)
}
