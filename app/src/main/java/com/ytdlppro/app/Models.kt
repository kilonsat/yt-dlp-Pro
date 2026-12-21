package com.ytdlppro.app

enum class ItemStatus(val label: String) {
    WAIT("في الانتظار"),
    RUN("جاري التحميل"),
    PAUSED("متوقف"),
    DONE("مكتمل"),
    FAIL("فشل")
}

data class QueueItem(
    val id: Int,
    val url: String,
    val isAudio: Boolean,
    val quality: String,
    val isPlaylist: Boolean,
    val embedThumb: Boolean,
    val subs: Boolean,
    val clipFrom: String,
    val clipTo: String,
    val progress: Float = 0f,
    val speed: String = "",
    val eta: String = "",
    val info: String = "",
    val status: ItemStatus = ItemStatus.WAIT,
    val outputName: String = "",
    val outputUri: String = "",
    val title: String = "",
    val thumbUrl: String = "",
    val durationSec: Long = 0L,
    val playlistItems: String = ""
)

data class AppSettings(
    val speedLimit: String = "",      // "", "256K", "512K", "1M", "2M", "5M"
    val parallelCount: Int = 2,
    val preferH264: Boolean = false,
    val saveThumbFile: Boolean = false,
    val beepOnDone: Boolean = true,
    val autoUpdate: Boolean = true,   // التحديث التلقائي (مرة يوميًا كحد أقصى)
    val wifiOnly: Boolean = false,
    val subLangs: String = DEFAULT_SUB_LANGS,
    val nameTemplate: String = "title",   // title | uploader | index
    val saveFolder: String = "YtDlpPro"
)
