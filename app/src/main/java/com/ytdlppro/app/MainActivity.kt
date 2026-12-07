package com.ytdlppro.app

import android.content.Context
import android.media.AudioManager
import android.media.ToneGenerator
import android.os.Bundle
import android.os.Environment
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalClipboardManager
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.AnnotatedString
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.yausername.ffmpeg.FFmpeg
import com.yausername.youtubedl_android.YoutubeDL
import com.yausername.youtubedl_android.YoutubeDLRequest
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import java.io.File
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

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
    val status: ItemStatus = ItemStatus.WAIT
)

data class AppSettings(
    val speedLimit: String = "",      // "", "256K", "512K", "1M", "2M", "5M"
    val parallelCount: Int = 2,
    val preferH264: Boolean = false,
    val saveThumbFile: Boolean = false,
    val beepOnDone: Boolean = true,
    val autoUpdate: Boolean = true    // التحديث التلقائي عند التشغيل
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

private const val PREFS_NAME = "ytdlp_pro_prefs"

private fun loadSettings(context: Context): AppSettings {
    val sp = context.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)
    return AppSettings(
        speedLimit = sp.getString("speedLimit", "") ?: "",
        parallelCount = sp.getInt("parallelCount", 2).coerceIn(1, 6),
        preferH264 = sp.getBoolean("preferH264", false),
        saveThumbFile = sp.getBoolean("saveThumbFile", false),
        beepOnDone = sp.getBoolean("beepOnDone", true),
        autoUpdate = sp.getBoolean("autoUpdate", true)
    )
}

private fun saveSettings(context: Context, s: AppSettings) {
    context.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)
        .edit()
        .putString("speedLimit", s.speedLimit)
        .putInt("parallelCount", s.parallelCount)
        .putBoolean("preferH264", s.preferH264)
        .putBoolean("saveThumbFile", s.saveThumbFile)
        .putBoolean("beepOnDone", s.beepOnDone)
        .putBoolean("autoUpdate", s.autoUpdate)
        .apply()
}

private fun formatEta(seconds: Long): String {
    if (seconds <= 0L) return ""
    val h = seconds / 3600
    val m = (seconds % 3600) / 60
    val s = seconds % 60
    return if (h > 0) String.format("%d:%02d:%02d", h, m, s) else String.format("%02d:%02d", m, s)
}

private fun extractSpeedFromLine(line: String): String {
    val idx = line.indexOf("at ")
    if (idx == -1) return ""
    val rest = line.substring(idx + 3).trim()
    val end = rest.indexOfFirst { it == ' ' || it == '\r' || it == '\n' }
    val token = if (end > 0) rest.substring(0, end) else rest
    return if (token.contains("/s")) token else ""
}

@Composable
fun YtDlpProApp() {
    val context = LocalContext.current
    val clipboard = LocalClipboardManager.current
    val scope = rememberCoroutineScope()

    var engineReady by remember { mutableStateOf(false) }
    var isUpdating by remember { mutableStateOf(false) }
    var showSettings by remember { mutableStateOf(false) }
    var showTerminal by remember { mutableStateOf(false) }
    var settings by remember { mutableStateOf(loadSettings(context.applicationContext)) }
    var statusText by remember { mutableStateOf("جاري تهيئة yt-dlp و ffmpeg...") }

    val terminalLogs = remember { mutableStateListOf<String>() }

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

    fun appendLog(msg: String) {
        if (msg.isBlank()) return
        val time = SimpleDateFormat("HH:mm:ss", Locale.US).format(Date())
        scope.launch(Dispatchers.Main) {
            if (terminalLogs.size > 400) terminalLogs.removeAt(0)
            terminalLogs.add("[$time] $msg")
        }
    }

    fun runUpdate(isAuto: Boolean = false) {
        if (isUpdating) return
        isUpdating = true
        statusText = if (isAuto) "جاري التحقق من تحديث yt-dlp تلقائيًا..." else "جاري تحديث yt-dlp..."
        appendLog(if (isAuto) "$ yt-dlp -U (auto)" else "$ yt-dlp -U")
        scope.launch(Dispatchers.IO) {
            try {
                val res = YoutubeDL.getInstance().updateYoutubeDL(context.applicationContext)
                val label = res?.name ?: "ALREADY_UP_TO_DATE"
                appendLog("Update result: $label")
                withContext(Dispatchers.Main) {
                    statusText = if (isAuto) "جاهز — الحفظ في Download/YtDlpPro" else "حالة التحديث: $label"
                }
            } catch (e: Exception) {
                appendLog("Update ERROR: ${e.message}")
                withContext(Dispatchers.Main) {
                    statusText = if (isAuto) "جاهز (تعذر التحديث التلقائي)" else "تعذر التحديث: ${e.message?.take(60) ?: "خطأ"}"
                }
            } finally {
                withContext(Dispatchers.Main) {
                    isUpdating = false
                }
            }
        }
    }

    LaunchedEffect(Unit) {
        withContext(Dispatchers.IO) {
            try {
                appendLog("Initializing YoutubeDL & FFmpeg...")
                YoutubeDL.getInstance().init(context.applicationContext)
                FFmpeg.getInstance().init(context.applicationContext)
                appendLog("Engine initialized successfully.")
                withContext(Dispatchers.Main) {
                    engineReady = true
                    statusText = "جاهز — الحفظ في Download/YtDlpPro"
                    if (settings.autoUpdate) {
                        runUpdate(isAuto = true)
                    }
                }
            } catch (e: Exception) {
                appendLog("Init ERROR: ${e.stackTraceToString()}")
                withContext(Dispatchers.Main) {
                    statusText = "خطأ في التهيئة: ${e.message ?: "غير معروف"}"
                }
            }
        }
    }

    fun updateItem(id: Int, transform: (QueueItem) -> QueueItem) {
        val idx = queue.indexOfFirst { it.id == id }
        if (idx != -1) queue[idx] = transform(queue[idx])
    }

    fun playDoneBeep() {
        if (!settings.beepOnDone) return
        try {
            val tg = ToneGenerator(AudioManager.STREAM_NOTIFICATION, 80)
            tg.startTone(ToneGenerator.TONE_PROP_ACK, 200)
        } catch (_: Exception) {
        }
    }

    fun startItem(item: QueueItem) {
        if (!engineReady) return
        val processId = "task_${item.id}"
        jobs[item.id]?.cancel()
        updateItem(item.id) {
            it.copy(status = ItemStatus.RUN, speed = "", eta = "", info = "جاري التحضير...")
        }
        appendLog("$ yt-dlp -- ${item.url}")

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
                if (settings.speedLimit.isNotEmpty()) {
                    req.addOption("--limit-rate", settings.speedLimit)
                }

                if (!item.isAudio) {
                    when (item.quality) {
                        "1080p" -> req.addOption("-f", "bv*[height<=1080]+ba/b[height<=1080]/bv*+ba/b")
                        "720p" -> req.addOption("-f", "bv*[height<=720]+ba/b[height<=720]/bv*+ba/b")
                        "480p" -> req.addOption("-f", "bv*[height<=480]+ba/b[height<=480]/bv*+ba/b")
                        else -> req.addOption("-f", "bv*+ba/b")
                    }
                    if (settings.preferH264) {
                        req.addOption("-S", "vcodec:h264,res,acodec:m4a")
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
                }
                if (settings.saveThumbFile) {
                    req.addOption("--write-thumbnail")
                }
                if (item.embedThumb || settings.saveThumbFile) {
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

                YoutubeDL.getInstance().execute(req, processId) { progress, etaInSeconds, line ->
                    val pct = (progress / 100f).coerceIn(0f, 1f)
                    val spd = extractSpeedFromLine(line)
                    val etaStr = formatEta(etaInSeconds)
                    if (!line.startsWith("[download]   ")) {
                        appendLog(line)
                    }
                    scope.launch(Dispatchers.Main) {
                        updateItem(item.id) { cur ->
                            if (cur.status == ItemStatus.RUN) {
                                cur.copy(
                                    progress = pct,
                                    speed = if (spd.isNotEmpty()) spd else cur.speed,
                                    eta = if (etaStr.isNotEmpty()) etaStr else cur.eta,
                                    info = line.take(65)
                                )
                            } else {
                                cur
                            }
                        }
                    }
                }

                appendLog("--- Completed: ${item.url}")
                withContext(Dispatchers.Main) {
                    updateItem(item.id) {
                        it.copy(status = ItemStatus.DONE, progress = 1f, eta = "", info = "اكتمل التحميل")
                    }
                    playDoneBeep()
                }
            } catch (e: Exception) {
                appendLog("ERROR [${item.id}]: ${e.message}")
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
        appendLog("--- Stopped task #$id")
        updateItem(id) { it.copy(status = ItemStatus.PAUSED, info = "تم الإيقاف") }
    }

    fun startPendingQueue() {
        val activeCount = queue.count { it.status == ItemStatus.RUN }
        val slots = (settings.parallelCount - activeCount).coerceAtLeast(0)
        if (slots <= 0) return
        queue.filter {
            it.status == ItemStatus.WAIT || it.status == ItemStatus.PAUSED || it.status == ItemStatus.FAIL
        }.take(slots).forEach { startItem(it) }
    }

    val qualities = if (isAudio) listOf("MP3", "M4A", "FLAC") else listOf("الأفضل", "1080p", "720p", "480p")

    // نافذة الإعدادات
    if (showSettings) {
        var tempLimit by remember(settings) { mutableStateOf(settings.speedLimit) }
        var tempPar by remember(settings) { mutableIntStateOf(settings.parallelCount) }
        var tempH264 by remember(settings) { mutableStateOf(settings.preferH264) }
        var tempSaveThumb by remember(settings) { mutableStateOf(settings.saveThumbFile) }
        var tempBeep by remember(settings) { mutableStateOf(settings.beepOnDone) }
        var tempAutoUpd by remember(settings) { mutableStateOf(settings.autoUpdate) }

        val limits = listOf(
            "" to "غير محدود",
            "256K" to "256 KB/s",
            "512K" to "512 KB/s",
            "1M" to "1 MB/s",
            "2M" to "2 MB/s",
            "5M" to "5 MB/s"
        )

        AlertDialog(
            onDismissRequest = { showSettings = false },
            title = { Text("الإعدادات") },
            text = {
                Column(
                    modifier = Modifier.verticalScroll(rememberScrollState()),
                    verticalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    Text("الحد من سرعة التنزيل", style = MaterialTheme.typography.labelLarge)
                    Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        limits.take(3).forEach { (valCode, label) ->
                            FilterChip(
                                selected = tempLimit == valCode,
                                onClick = { tempLimit = valCode },
                                label = { Text(label, fontSize = 12.sp) }
                            )
                        }
                    }
                    Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        limits.drop(3).forEach { (valCode, label) ->
                            FilterChip(
                                selected = tempLimit == valCode,
                                onClick = { tempLimit = valCode },
                                label = { Text(label, fontSize = 12.sp) }
                            )
                        }
                    }

                    Text("تنزيلات متوازية: $tempPar", style = MaterialTheme.typography.labelLarge)
                    Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        listOf(1, 2, 3, 4).forEach { n ->
                            FilterChip(
                                selected = tempPar == n,
                                onClick = { tempPar = n },
                                label = { Text("$n") }
                            )
                        }
                    }

                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Checkbox(checked = tempAutoUpd, onCheckedChange = { tempAutoUpd = it })
                        Text("تحديث yt-dlp تلقائيًا عند كل تشغيل")
                    }
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Checkbox(checked = tempH264, onCheckedChange = { tempH264 = it })
                        Text("تفضيل ترميز H.264")
                    }
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Checkbox(checked = tempSaveThumb, onCheckedChange = { tempSaveThumb = it })
                        Text("حفظ الصورة المصغّرة كملف منفصل")
                    }
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Checkbox(checked = tempBeep, onCheckedChange = { tempBeep = it })
                        Text("تنبيه صوتي عند الاكتمال")
                    }

                    HorizontalDivider()

                    // زر فتح الـ Terminal من داخل الإعدادات
                    OutlinedButton(
                        onClick = { showTerminal = true },
                        modifier = Modifier.fillMaxWidth()
                    ) {
                        Text("فتح Terminal (سجل العمليات والأخطاء)")
                    }
                }
            },
            confirmButton = {
                Button(onClick = {
                    val updated = AppSettings(
                        speedLimit = tempLimit,
                        parallelCount = tempPar,
                        preferH264 = tempH264,
                        saveThumbFile = tempSaveThumb,
                        beepOnDone = tempBeep,
                        autoUpdate = tempAutoUpd
                    )
                    settings = updated
                    saveSettings(context.applicationContext, updated)
                    showSettings = false
                    statusText = "تم حفظ الإعدادات"
                }) { Text("حفظ") }
            },
            dismissButton = {
                TextButton(onClick = { showSettings = false }) { Text("إلغاء") }
            }
        )
    }

    // نافذة الـ Terminal
    if (showTerminal) {
        AlertDialog(
            onDismissRequest = { showTerminal = false },
            title = { Text("Terminal — سجل النظام") },
            text = {
                Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Box(
                        modifier = Modifier
                            .fillMaxWidth()
                            .height(280.dp)
                            .background(Color(0xFF0D0F14), RoundedCornerShape(8.dp))
                            .padding(8.dp)
                            .verticalScroll(rememberScrollState())
                    ) {
                        Text(
                            text = if (terminalLogs.isEmpty()) "لا توجد سجلات بعد..." else terminalLogs.joinToString("\n"),
                            color = Color(0xFF4ADE80),
                            fontFamily = FontFamily.Monospace,
                            fontSize = 11.sp,
                            lineHeight = 15.sp
                        )
                    }
                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        OutlinedButton(onClick = {
                            clipboard.setText(AnnotatedString(terminalLogs.joinToString("\n")))
                        }) {
                            Text("نسخ السجل")
                        }
                        OutlinedButton(onClick = { terminalLogs.clear() }) {
                            Text("مسح")
                        }
                    }
                }
            },
            confirmButton = {
                Button(onClick = { showTerminal = false }) { Text("إغلاق") }
            }
        )
    }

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
            Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                OutlinedButton(onClick = { showSettings = true }) {
                    Text("الإعدادات")
                }
                OutlinedButton(
                    enabled = engineReady && !isUpdating,
                    onClick = { runUpdate(isAuto = false) }
                ) {
                    Text(if (isUpdating) "جاري..." else "تحديث")
                }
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
                onClick = { startPendingQueue() }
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
                        Text(
                            "${if (item.isAudio) "موسيقى" else "فيديو"} · ${item.quality} · ${item.status.label}",
                            style = MaterialTheme.typography.bodySmall
                        )
                        Row(
                            modifier = Modifier.fillMaxWidth(),
                            horizontalArrangement = Arrangement.SpaceBetween
                        ) {
                            Text(
                                text = if (item.speed.isNotEmpty()) "السرعة: ${item.speed}" else "السرعة: --",
                                style = MaterialTheme.typography.labelSmall
                            )
                            Text(
                                text = if (item.eta.isNotEmpty()) "المتبقي: ${item.eta}" else "المتبقي: --",
                                style = MaterialTheme.typography.labelSmall
                            )
                            Text(
                                text = "${(item.progress * 100).toInt()}%",
                                style = MaterialTheme.typography.labelSmall
                            )
                        }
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
