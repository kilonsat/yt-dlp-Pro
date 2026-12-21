package com.ytdlppro.app

import android.content.Context
import org.json.JSONArray
import org.json.JSONObject
import java.io.File

/** حفظ قائمة التنزيل في ملف JSON داخل مساحة التطبيق الخاصة. */
object QueueStore {
    private const val FILE_NAME = "queue.json"

    @Synchronized
    fun save(context: Context, items: List<QueueItem>) {
        val arr = JSONArray()
        items.forEach { arr.put(toJson(it)) }
        val target = File(context.filesDir, FILE_NAME)
        val tmp = File(context.filesDir, "$FILE_NAME.tmp")
        tmp.writeText(arr.toString())
        if (!tmp.renameTo(target)) {
            target.delete()
            tmp.renameTo(target)
        }
    }

    @Synchronized
    fun load(context: Context): List<QueueItem> {
        val file = File(context.filesDir, FILE_NAME)
        if (!file.exists()) return emptyList()
        return try {
            val arr = JSONArray(file.readText())
            (0 until arr.length()).mapNotNull { i ->
                try {
                    fromJson(arr.getJSONObject(i))
                } catch (_: Exception) {
                    null
                }
            }
        } catch (_: Exception) {
            emptyList()
        }
    }

    private fun toJson(i: QueueItem) = JSONObject().apply {
        put("id", i.id)
        put("url", i.url)
        put("isAudio", i.isAudio)
        put("quality", i.quality)
        put("isPlaylist", i.isPlaylist)
        put("embedThumb", i.embedThumb)
        put("subs", i.subs)
        put("clipFrom", i.clipFrom)
        put("clipTo", i.clipTo)
        put("progress", i.progress.toDouble())
        put("info", i.info)
        put("status", i.status.name)
        put("outputName", i.outputName)
        put("outputUri", i.outputUri)
        put("title", i.title)
        put("thumbUrl", i.thumbUrl)
        put("durationSec", i.durationSec)
        put("playlistItems", i.playlistItems)
    }

    private fun fromJson(o: JSONObject) = QueueItem(
        id = o.getInt("id"),
        url = o.getString("url"),
        isAudio = o.optBoolean("isAudio", false),
        quality = o.optString("quality", "الأفضل"),
        isPlaylist = o.optBoolean("isPlaylist", false),
        embedThumb = o.optBoolean("embedThumb", true),
        subs = o.optBoolean("subs", false),
        clipFrom = o.optString("clipFrom", ""),
        clipTo = o.optString("clipTo", ""),
        progress = o.optDouble("progress", 0.0).toFloat(),
        info = o.optString("info", ""),
        status = try {
            ItemStatus.valueOf(o.optString("status", "WAIT"))
        } catch (_: Exception) {
            ItemStatus.WAIT
        },
        outputName = o.optString("outputName", ""),
        outputUri = o.optString("outputUri", ""),
        title = o.optString("title", ""),
        thumbUrl = o.optString("thumbUrl", ""),
        durationSec = o.optLong("durationSec", 0L),
        playlistItems = o.optString("playlistItems", "")
    )
}
