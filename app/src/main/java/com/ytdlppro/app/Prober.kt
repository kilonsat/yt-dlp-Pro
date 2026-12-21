package com.ytdlppro.app

import android.content.Context
import com.yausername.youtubedl_android.YoutubeDL
import com.yausername.youtubedl_android.YoutubeDLRequest
import org.json.JSONObject
import java.io.File

data class HeightOption(val height: Int, val sizeBytes: Long)   // sizeBytes = 0 يعني غير معروف
data class VideoProbe(
    val title: String,
    val thumbUrl: String,
    val durationSec: Long,
    val heights: List<HeightOption>
)
data class PlaylistEntry(val index: Int, val title: String, val durationSec: Long)

/** يشغّل yt-dlp بخيار --dump-json ويحلّل الناتج بنفسه (دون الاعتماد على صنف VideoInfo في المكتبة). */
object Prober {
    private const val PLAYLIST_LIMIT = 300

    fun cookiesFile(context: Context) = File(context.filesDir, "cookies.txt")

    fun applyCommon(context: Context, req: YoutubeDLRequest) {
        val c = cookiesFile(context)
        if (c.exists() && c.length() > 0) req.addOption("--cookies", c.absolutePath)
    }

    private fun JSONObject.str(key: String): String = if (isNull(key)) "" else optString(key, "")

    private fun firstJson(out: String): JSONObject {
        val line = out.lineSequence().map { it.trim() }.firstOrNull { it.startsWith("{") }
            ?: throw IllegalStateException("لم يُرجع yt-dlp أي بيانات")
        return JSONObject(line)
    }

    fun probeVideo(context: Context, url: String): VideoProbe {
        val req = YoutubeDLRequest(url)
        req.addOption("--dump-json")
        req.addOption("--no-playlist")
        req.addOption("--no-warnings")
        applyCommon(context, req)
        val json = firstJson(YoutubeDL.getInstance().execute(req).out)

        val bestVideo = HashMap<Int, Long>()
        var bestAudio = 0L
        val formats = json.optJSONArray("formats")
        if (formats != null) {
            for (i in 0 until formats.length()) {
                val f = formats.optJSONObject(i) ?: continue
                val vcodec = f.str("vcodec").ifEmpty { "none" }
                val acodec = f.str("acodec").ifEmpty { "none" }
                val h = f.optInt("height", 0)
                val size = maxOf(f.optLong("filesize", 0L), f.optLong("filesize_approx", 0L))
                if (vcodec != "none" && h > 0) {
                    bestVideo[h] = maxOf(bestVideo[h] ?: 0L, size)
                } else if (vcodec == "none" && acodec != "none") {
                    bestAudio = maxOf(bestAudio, size)
                }
            }
        }
        val heights = bestVideo.entries
            .map { HeightOption(it.key, if (it.value > 0) it.value + bestAudio else 0L) }
            .sortedByDescending { it.height }

        return VideoProbe(
            title = json.str("title").trim(),
            thumbUrl = json.str("thumbnail"),
            durationSec = json.optLong("duration", 0L),
            heights = heights
        )
    }

    fun probePlaylist(context: Context, url: String): List<PlaylistEntry> {
        val req = YoutubeDLRequest(url)
        req.addOption("--flat-playlist")
        req.addOption("--dump-single-json")
        req.addOption("--yes-playlist")
        req.addOption("--playlist-end", PLAYLIST_LIMIT.toString())
        req.addOption("--no-warnings")
        applyCommon(context, req)
        val json = firstJson(YoutubeDL.getInstance().execute(req).out)
        val entries = json.optJSONArray("entries")
            ?: throw IllegalStateException("الرابط ليس قائمة تشغيل")
        val list = mutableListOf<PlaylistEntry>()
        for (i in 0 until entries.length()) {
            val e = entries.optJSONObject(i) ?: continue
            list.add(
                PlaylistEntry(
                    index = i + 1,
                    title = e.str("title").ifEmpty { "(بدون عنوان)" },
                    durationSec = e.optLong("duration", 0L)
                )
            )
        }
        return list
    }
}
