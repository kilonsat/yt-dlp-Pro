package com.ytdlppro.app

import android.os.Bundle
import android.os.Environment
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalClipboardManager
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import com.yausername.ffmpeg.FFmpeg
import com.yausername.youtubedl_android.YoutubeDL
import com.yausername.youtubedl_android.YoutubeDLRequest
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import java.io.File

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
    val info: String = "",
    val status: ItemStatus = ItemStatus.WAIT
)

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent {
            MaterialTheme(colorScheme = darkColorScheme()) {
                Surface(modifier = Modifier.fillMaxSize()) {
                    YtDlpProApp()
                }
            }
        }
    }
}

@Composable
fun YtDlpProApp() {
    val context = LocalContext.current
    val clipboard = LocalClipboardManager.current
    val scope = rememberCoroutineScope()

    var engineReady by remember { mutableStateOf(false) }
    var statusText by remember { mutableStateOf("جاري تهيئة yt-dlp و ffmpeg...") }

    var urlInput by remember { mutableStateOf("") }
    var isAudio by remember { mutableStateOf(false) }
    var selectedQuality by remember { mutableStateOf("الأفضل") }
    var isClip by remember { mutableStateOf(false) }
    var clipFrom by remember { mutableStateOf("") }
    var clipTo by remember { mutableStateOf("") }
    var isPlaylist by remember { mutableStateOf(false) }
    var embedThumb by remember { mutableStateOf(true) }
    var subs by remember { mutableStateOf(false) }

    var nextId by remember { mutableIntStateOf(1) }
    val queue = remember { mutableStateListOf<QueueItem>() }
    val jobs = remember { mutableMapOf<Int, Job>() }

    LaunchedEffect(Unit) {
        withContext(Dispatchers.IO) {
            try {
                YoutubeDL.getInstance().init(context.applicationContext)
                FFmpeg.getInstance().init(context.applicationContext)
                engineReady = true
                statusText = "جاهز — الحفظ في Download/YtDlpPro"
            } catch (e: Exception) {
                statusText = "خطأ في التهيئة: ${e.message}"
            }
        }
    }

    fun updateItem(id: Int, transform: (QueueItem) -> QueueItem) {
        val idx = queue.indexOfFirst { it.id == id }
        if (idx != -1) queue[idx] = transform(queue[idx])
    }

    fun startItem(item: QueueItem) {
        if (!engineReady) return
        val processId = "task_${item.id}"
        jobs[item.id]?.cancel()
        updateItem(item.id) { it.copy(status = ItemStatus.RUN, info = "جاري التحضير...") }

        jobs[item.id] = scope.launch(Dispatchers.IO) {
            try {
                val baseDir = File(
                    Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS),
                    if (item.isAudio) "YtDlpPro/Music" else "YtDlpPro/Videos"
                )
                if (!baseDir.exists()) baseDir.mkdirs()

                val req = YoutubeDLRequest(item.url)
                req.addOption("--no-mtime")
                req.addOption("--embed-metadata")
                req.addOption(if (item.isPlaylist) "--yes-playlist" else "--no-playlist")

                if (!item.isAudio) {
                    when (item.quality) {
                        "1080p" -> req.addOption("-f", "bv*[height<=1080]+ba/b[height<=1080]/bv*+ba/b")
                        "720p" -> req.addOption("-f", "bv*[height<=720]+ba/b[height<=720]/bv*+ba/b")
                        "480p" -> req.addOption("-f", "bv*[height<=480]+ba/b[height<=480]/bv*+ba/b")
                        else -> req.addOption("-f", "bv*+ba/b")
                    }
                    req.addOption("--merge-output-format", "mp4")
                    if (item.subs) {
                        req.addOption("--write-subs")
                        req.addOption("--write-auto-subs")
                        req.addOption("--sub-langs", "ar.*,en.*")
                        req.addOption("--embed-subs")
                    }
                } else {
                    req.addOption("-f", "ba/b")
                    req.addOption("-x")
                    req.addOption("--audio-format", item.quality.lowercase())
                    req.addOption("--audio-quality", "0")
                }

                if (item.embedThumb) {
                    req.addOption("--embed-thumbnail")
                    req.addOption("--convert-thumbnails", "jpg")
                }

                if (!item.isPlaylist && (item.clipFrom.isNotEmpty() || item.clipTo.isNotEmpty())) {
                    val f = item.clipFrom.ifEmpty { "0" }
                    val t = item.clipTo.ifEmpty { "inf" }
                    req.addOption("--download-sections", "*$f-$t")
                    req.addOption("--force-keyframes-at-cuts")
                }

                req.addOption("-P", baseDir.absolutePath)
                req.addOption("-o", "%(title).100s.%(ext)s")

                YoutubeDL.getInstance().execute(req, processId) { progress, _, line ->
                    val pct = (progress / 100f).coerceIn(0f, 1f)
                    scope.launch(Dispatchers.Main) {
                        updateItem(item.id) {
                            if (it.status == ItemStatus.RUN) it.copy(progress = pct, info = line.take(60)) else it
                        }
                    }
                }

                withContext(Dispatchers.Main) {
                    updateItem(item.id) { it.copy(status = ItemStatus.DONE, progress = 1f, info = "اكتمل التحميل") }
                }
            } catch (e: Exception) {
                withContext(Dispatchers.Main) {
                    val cur = queue.find { it.id == item.id }
                    if (cur?.status != ItemStatus.PAUSED) {
                        updateItem(item.id) {
                            it.copy(status = ItemStatus.FAIL, info = e.message?.take(80) ?: "فشل التحميل")
                        }
                    }
                }
            }
        }
    }

    fun stopItem(id: Int) {
        YoutubeDL.getInstance().destroyProcessById("task_$id")
        jobs[id]?.cancel()
        updateItem(id) { it.copy(status = ItemStatus.PAUSED, info = "تم الإيقاف") }
    }

    val qualities = if (isAudio) listOf("MP3", "M4A", "FLAC") else listOf("الأفضل", "1080p", "720p", "480p")

    Column(
        modifier = Modifier
            .fillMaxSize()
            .statusBarsPadding()
            .padding(14.dp),
        verticalArrangement = Arrangement.spacedBy(8.dp)
    ) {
        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically
        ) {
            Text("yt-dlp Pro", style = MaterialTheme.typography.headlineSmall)
            OutlinedButton(
                enabled = engineReady,
                onClick = {
                    scope.launch(Dispatchers.IO) {
                        statusText = "جاري تحديث yt-dlp..."
                        val st = YoutubeDL.getInstance().updateYoutubeDL(context.applicationContext)
                        statusText = "حالة التحديث: $st"
                    }
                }
            ) {
                Text("تحديث yt-dlp")
            }
        }

        Text(statusText, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.primary)

        Row(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalAlignment = Alignment.CenterVertically) {
            OutlinedTextField(
                value = urlInput,
                onValueChange = { urlInput = it },
                label = { Text("الرابط") },
                singleLine = true,
                modifier = Modifier.weight(1f)
            )
            OutlinedButton(onClick = {
                clipboard.getText()?.text?.trim()?.let { if (it.isNotEmpty()) urlInput = it }
            }) {
                Text("لصق")
            }
        }

        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            FilterChip(selected = !isAudio, onClick = { isAudio = false; selectedQuality = "الأفضل" }, label = { Text("فيديو") })
            FilterChip(selected = isAudio, onClick = { isAudio = true; selectedQuality = "MP3" }, label = { Text("موسيقى") })
            FilterChip(selected = isClip, onClick = { isClip = !isClip }, label = { Text("مقتطف") })
        }

        Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
            qualities.forEach { q ->
                FilterChip(selected = selectedQuality == q, onClick = { selectedQuality = q }, label = { Text(q) })
            }
        }

        if (isClip) {
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                OutlinedTextField(
                    value = clipFrom,
                    onValueChange = { clipFrom = it },
                    label = { Text("من 00:30") },
                    singleLine = true,
                    modifier = Modifier.weight(1f)
                )
                OutlinedTextField(
                    value = clipTo,
                    onValueChange = { clipTo = it },
                    label = { Text("إلى 01:45") },
                    singleLine = true,
                    modifier = Modifier.weight(1f)
                )
            }
        }

        Row(horizontalArrangement = Arrangement.spacedBy(10.dp), verticalAlignment = Alignment.CenterVertically) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Checkbox(checked = isPlaylist, onCheckedChange = { isPlaylist = it })
                Text("قائمة")
            }
            Row(verticalAlignment = Alignment.CenterVertically) {
                Checkbox(checked = embedThumb, onCheckedChange = { embedThumb = it })
                Text("صورة")
            }
            Row(verticalAlignment = Alignment.CenterVertically) {
                Checkbox(checked = subs, onCheckedChange = { subs = it })
                Text("ترجمة")
            }
        }

        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Button(
                onClick = {
                    val u = urlInput.trim()
                    if (u.isNotEmpty()) {
                        queue.add(
                            QueueItem(
                                id = nextId++,
                                url = u,
                                isAudio = isAudio,
                                quality = selectedQuality,
                                isPlaylist = isPlaylist,
                                embedThumb = embedThumb,
                                subs = subs,
                                clipFrom = if (isClip) clipFrom.trim() else "",
                                clipTo = if (isClip) clipTo.trim() else ""
                            )
                        )
                        urlInput = ""
                    }
                },
                modifier = Modifier.weight(1f)
            ) {
                Text("+ إضافة للقائمة")
            }
            Button(
                enabled = engineReady,
                onClick = {
                    queue.filter { it.status == ItemStatus.WAIT || it.status == ItemStatus.PAUSED || it.status == ItemStatus.FAIL }
                        .forEach { startItem(it) }
                }
            ) {
                Text("بدء الكل")
            }
        }

        HorizontalDivider()

        LazyColumn(modifier = Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            items(queue, key = { it.id }) { item ->
                Card(modifier = Modifier.fillMaxWidth()) {
                    Column(modifier = Modifier.padding(10.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                        Text(item.url, maxLines = 1, style = MaterialTheme.typography.titleSmall)
                        Text("${if (item.isAudio) "موسيقى" else "فيديو"} · ${item.quality} · ${item.status.label}", style = MaterialTheme.typography.bodySmall)
                        if (item.info.isNotEmpty()) {
                            Text(item.info, maxLines = 1, style = MaterialTheme.typography.labelSmall)
                        }
                        LinearProgressIndicator(progress = { item.progress }, modifier = Modifier.fillMaxWidth())
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            if (item.status == ItemStatus.RUN) {
                                OutlinedButton(onClick = { stopItem(item.id) }) { Text("إيقاف") }
                            } else if (item.status != ItemStatus.DONE) {
                                Button(enabled = engineReady, onClick = { startItem(item) }) { Text("تشغيل") }
                            }
                            TextButton(onClick = {
                                stopItem(item.id)
                                queue.removeAll { it.id == item.id }
                            }) { Text("حذف") }
                        }
                    }
                }
            }
        }
    }
}
