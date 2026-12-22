package com.ytdlppro.app

import android.content.Context
import android.net.Uri
import android.media.AudioManager
import android.media.ToneGenerator
import com.yausername.ffmpeg.FFmpeg
import com.yausername.youtubedl_android.YoutubeDL
import com.yausername.youtubedl_android.YoutubeDLRequest
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.delay
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.flow.update
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import java.io.IOException
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.atomic.AtomicInteger

/**
 * محرك التنزيل على مستوى العملية (Process). حالة القائمة هنا وليست في الواجهة،
 * لذلك تبقى التنزيلات حيّة عند تدوير الشاشة أو إغلاق النشاط، وتحميها DownloadService.
 */
object DownloadEngine {
    private const val MAX_ATTEMPTS = 3
    private const val AUTO_UPDATE_INTERVAL_MS = 24L * 60 * 60 * 1000

    private val URL_REGEX = Regex("^https?://\\S+$", RegexOption.IGNORE_CASE)
    private val TIME_REGEX = Regex("^\\d+(:\\d{1,2}){0,2}(\\.\\d+)?$")

    private lateinit var app: Context
    private var initialized = false
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val jobs = ConcurrentHashMap<Int, Job>()
    private val pendingStart = ConcurrentHashMap.newKeySet<Int>()   // عناصر طُلب بدؤها قبل جاهزية المحرك
    private val nextId = AtomicInteger(1)

    @Volatile
    private var autoRun = false

    private val _queue = MutableStateFlow<List<QueueItem>>(emptyList())
    val queue: StateFlow<List<QueueItem>> = _queue.asStateFlow()

    private val _logs = MutableStateFlow<List<String>>(emptyList())
    val logs: StateFlow<List<String>> = _logs.asStateFlow()

    private val _engineReady = MutableStateFlow(false)
    val engineReady: StateFlow<Boolean> = _engineReady.asStateFlow()

    private val _isUpdating = MutableStateFlow(false)
    val isUpdating: StateFlow<Boolean> = _isUpdating.asStateFlow()

    private val _statusText = MutableStateFlow("جاري تهيئة yt-dlp و ffmpeg...")
    val statusText: StateFlow<String> = _statusText.asStateFlow()

    private val _settings = MutableStateFlow(AppSettings())
    val settings: StateFlow<AppSettings> = _settings.asStateFlow()

    private val _hasCookies = MutableStateFlow(false)
    val hasCookies: StateFlow<Boolean> = _hasCookies.asStateFlow()

    private fun readyText() = "جاهز — الحفظ في Download/${_settings.value.saveFolder}"

    // ───────────────────────── التهيئة ─────────────────────────

    @Synchronized
    fun init(context: Context) {
        if (initialized) return
        initialized = true
        app = context.applicationContext

        _settings.value = SettingsStore.load(app)
        _hasCookies.value = Prober.cookiesFile(app).exists()

        // أي مهمة كانت "جارية" عند إغلاق التطبيق تصبح "متوقفة" ويمكن استئنافها
        val restored = QueueStore.load(app).map {
            if (it.status == ItemStatus.RUN) {
                it.copy(
                    status = ItemStatus.PAUSED, speed = "", eta = "",
                    info = "توقف بسبب إغلاق التطبيق — اضغط تشغيل للمتابعة"
                )
            } else it
        }
        _queue.value = restored
        nextId.set((restored.maxOfOrNull { it.id } ?: 0) + 1)

        scope.launch { initEngine() }
    }

    private fun initEngine() {
        try {
            log("Initializing YoutubeDL & FFmpeg...")
            YoutubeDL.getInstance().init(app)
            FFmpeg.getInstance().init(app)
            log("Engine initialized successfully.")
            _engineReady.value = true
            _statusText.value = readyText()
            val waiting = pendingStart.toList()
            pendingStart.clear()
            waiting.forEach { startItem(it) }

            val due = System.currentTimeMillis() - SettingsStore.lastUpdate(app) > AUTO_UPDATE_INTERVAL_MS
            if (_settings.value.autoUpdate && due) runUpdate(isAuto = true)
        } catch (e: Exception) {
            log("Init ERROR: ${e.stackTraceToString()}")
            _statusText.value = "خطأ في التهيئة: ${e.message ?: "غير معروف"}"
        }
    }

    // ───────────────────────── السجل والحالة ─────────────────────────

    fun log(msg: String) {
        if (msg.isBlank()) return
        val time = SimpleDateFormat("HH:mm:ss", Locale.US).format(Date())
        _logs.update { (it + "[$time] $msg").takeLast(400) }
    }

    fun clearLogs() {
        _logs.value = emptyList()
    }

    fun setStatus(msg: String) {
        _statusText.value = msg
    }

    fun updateSettings(raw: AppSettings) {
        val s = raw.copy(
            saveFolder = sanitizeFolder(raw.saveFolder),
            subLangs = sanitizeLangs(raw.subLangs)
        )
        _settings.value = s
        SettingsStore.save(app, s)
        _statusText.value = "تم حفظ الإعدادات"
        pump()
    }

    fun runUpdate(isAuto: Boolean = false) {
        if (!_engineReady.value) return
        if (!_isUpdating.compareAndSet(false, true)) return
        _statusText.value = if (isAuto) "جاري التحقق من تحديث yt-dlp تلقائيًا..." else "جاري تحديث yt-dlp..."
        log(if (isAuto) "$ yt-dlp -U (auto)" else "$ yt-dlp -U")
        scope.launch {
            try {
                val res = YoutubeDL.getInstance().updateYoutubeDL(app)
                val label = res?.name ?: "ALREADY_UP_TO_DATE"
                SettingsStore.setLastUpdate(app, System.currentTimeMillis())
                log("Update result: $label")
                _statusText.value = if (isAuto) readyText() else "حالة التحديث: $label"
            } catch (e: Exception) {
                log("Update ERROR: ${e.message}")
                _statusText.value =
                    if (isAuto) "جاهز (تعذر التحديث التلقائي)" else "تعذر التحديث: ${e.message?.take(60) ?: "خطأ"}"
            } finally {
                _isUpdating.value = false
            }
        }
    }

    // ───────────────────────── إدارة القائمة ─────────────────────────

    /** يعيد رسالة خطأ بالعربية، أو null عند النجاح. */
    fun addItem(
        rawUrl: String, isAudio: Boolean, quality: String, isPlaylist: Boolean,
        embedThumb: Boolean, subs: Boolean, clipFrom: String, clipTo: String,
        playlistItems: String = "", startNow: Boolean = false
    ): String? {
        val url = rawUrl.trim()
        if (url.isEmpty()) return "أدخل رابطًا أولًا"
        if (!URL_REGEX.matches(url)) return "الرابط غير صالح — يجب أن يبدأ بـ http:// أو https://"

        val from = clipFrom.trim()
        val to = clipTo.trim()
        if (!isPlaylist) {
            for (t in listOf(from, to)) {
                if (t.isNotEmpty() && !TIME_REGEX.matches(t)) return "صيغة الوقت غير صحيحة (مثال: 00:30)"
            }
        }
        val plItems = playlistItems.trim().replace(" ", "")
        if (isPlaylist && plItems.isNotEmpty() && !Regex("^[0-9,\\-]+$").matches(plItems)) {
            return "صيغة عناصر القائمة غير صحيحة"
        }

        val item = QueueItem(
            id = nextId.getAndIncrement(),
            url = url, isAudio = isAudio, quality = quality, isPlaylist = isPlaylist,
            embedThumb = embedThumb, subs = subs, clipFrom = from, clipTo = to,
            playlistItems = if (isPlaylist) plItems else ""
        )
        _queue.update { it + item }
        persist()
        if (!isPlaylist) fetchMetadata(item.id, url)
        if (startNow) {
            if (_engineReady.value) {
                startItem(item.id)
            } else {
                pendingStart.add(item.id)
                mutate(item.id) { it.copy(info = "سيبدأ فور جاهزية المحرك...") }
            }
        }
        pump()
        return null
    }

    fun startAll() {
        _queue.update { list ->
            list.map {
                if (it.status == ItemStatus.PAUSED || it.status == ItemStatus.FAIL)
                    it.copy(status = ItemStatus.WAIT, info = "")
                else it
            }
        }
        persist()
        autoRun = true
        pump()
    }

    fun startItem(id: Int) {
        if (!_engineReady.value) return
        val item = _queue.value.firstOrNull { it.id == id } ?: return
        if (item.status == ItemStatus.RUN || item.status == ItemStatus.DONE) return

        if (_settings.value.wifiOnly && !isUnmetered(app)) {
            mutate(id, persist = true) {
                it.copy(
                    status = ItemStatus.PAUSED, speed = "", eta = "",
                    info = "بانتظار Wi-Fi — اتصل بشبكة Wi-Fi أو ألغِ خيار «Wi-Fi فقط»"
                )
            }
            return
        }

        jobs[id]?.cancel()
        mutate(id, persist = true) {
            it.copy(status = ItemStatus.RUN, speed = "", eta = "", info = "جاري التحضير...")
        }
        DownloadService.ensureRunning(app)
        jobs[id] = scope.launch {
            download(id)
            pump()
        }
    }

    fun stopItem(id: Int) {
        mutate(id, persist = true) {
            if (it.status == ItemStatus.RUN || it.status == ItemStatus.WAIT)
                it.copy(status = ItemStatus.PAUSED, speed = "", eta = "", info = "تم الإيقاف")
            else it
        }
        try {
            YoutubeDL.getInstance().destroyProcessById("task_$id")
        } catch (_: Exception) {
        }
        jobs[id]?.cancel()
        log("--- Stopped task #$id")
        pump()
    }

    fun stopAll() {
        autoRun = false
        _queue.value
            .filter { it.status == ItemStatus.RUN || it.status == ItemStatus.WAIT }
            .forEach { stopItem(it.id) }
    }

    fun removeItem(id: Int, deleteFile: Boolean = false) {
        val outputUri = _queue.value.firstOrNull { it.id == id }?.outputUri.orEmpty()
        stopItem(id)
        jobs.remove(id)
        if (deleteFile && outputUri.isNotEmpty()) {
            scope.launch {
                if (!FileActions.delete(app, outputUri)) log("تعذر حذف الملف من الجهاز")
            }
        }
        scope.launch { StorageHelper.workDir(app, id).deleteRecursively() }
        _queue.update { list -> list.filter { it.id != id } }
        persist()
    }

    /** يمسح العناصر المكتملة من السجل (لا يحذف الملفات). */
    fun clearHistory() {
        _queue.update { list -> list.filter { it.status != ItemStatus.DONE } }
        persist()
    }

    /** هل يوجد عمل جارٍ أو مجدول؟ تستخدمه الخدمة لتقرر متى تتوقف. */
    fun hasWork(): Boolean {
        val q = _queue.value
        return q.any { it.status == ItemStatus.RUN } ||
            (autoRun && q.any { it.status == ItemStatus.WAIT })
    }

    // ───────────────────────── الفحص والكوكيز ─────────────────────────

    suspend fun probeVideo(url: String): VideoProbe = withContext(Dispatchers.IO) {
        if (!_engineReady.value) throw IllegalStateException("المحرك غير جاهز بعد")
        Prober.probeVideo(app, url)
    }

    suspend fun probePlaylist(url: String): List<PlaylistEntry> = withContext(Dispatchers.IO) {
        if (!_engineReady.value) throw IllegalStateException("المحرك غير جاهز بعد")
        Prober.probePlaylist(app, url)
    }

    fun importCookies(uri: Uri) {
        scope.launch {
            try {
                val target = Prober.cookiesFile(app)
                val input = app.contentResolver.openInputStream(uri) ?: throw IOException("تعذر فتح الملف")
                var bytes = 0L
                input.use { inp -> target.outputStream().use { out -> bytes = inp.copyTo(out) } }
                if (bytes <= 0L || bytes > 5_000_000L) {
                    target.delete()
                    throw IOException("ملف غير صالح")
                }
                _hasCookies.value = true
                _statusText.value = "تم استيراد ملف الكوكيز"
                log("Cookies imported ($bytes bytes)")
            } catch (e: Exception) {
                _hasCookies.value = Prober.cookiesFile(app).exists()
                _statusText.value = "تعذر استيراد الكوكيز: ${e.message?.take(50) ?: "خطأ"}"
            }
        }
    }

    fun deleteCookies() {
        Prober.cookiesFile(app).delete()
        _hasCookies.value = false
        _statusText.value = "تم حذف ملف الكوكيز"
    }

    // ───────────────────────── المجدول ─────────────────────────

    @Synchronized
    private fun pump() {
        if (!autoRun || !_engineReady.value) return
        val running = _queue.value.count { it.status == ItemStatus.RUN }
        val slots = (_settings.value.parallelCount - running).coerceAtLeast(0)
        _queue.value.filter { it.status == ItemStatus.WAIT }
            .take(slots)
            .forEach { startItem(it.id) }
        if (_queue.value.none { it.status == ItemStatus.RUN || it.status == ItemStatus.WAIT }) {
            autoRun = false
        }
    }

    // ───────────────────────── التنزيل ─────────────────────────

    private suspend fun download(id: Int) {
        val item = _queue.value.firstOrNull { it.id == id } ?: return
        val workDir = StorageHelper.workDir(app, id)

        for (attempt in 1..MAX_ATTEMPTS) {
            try {
                workDir.mkdirs()
                val req = buildRequest(item, workDir.absolutePath)
                log("$ yt-dlp ${item.url}" + if (attempt > 1) " (attempt $attempt)" else "")

                YoutubeDL.getInstance().execute(req, "task_$id") { progress, etaInSeconds, line ->
                    onProgress(id, progress, etaInSeconds, line)
                }

                mutate(id) { it.copy(progress = 1f, speed = "", eta = "", info = "جاري النقل إلى التنزيلات...") }
                val saved = StorageHelper.publish(app, workDir, item.isAudio, _settings.value.saveFolder)
                if (saved.isEmpty()) throw IllegalStateException("لم يتم العثور على ملف ناتج")
                workDir.deleteRecursively()

                val first = saved.first()
                mutate(id, persist = true) {
                    it.copy(
                        status = ItemStatus.DONE, progress = 1f, speed = "", eta = "",
                        info = "اكتمل: ${first.name}", outputName = first.name, outputUri = first.uri,
                        title = it.title.ifEmpty { first.name.substringBeforeLast('.') }
                    )
                }
                log("--- Completed: ${item.url}")
                Notifier.done(app, id, first.name)
                playDoneBeep()
                return
            } catch (e: CancellationException) {
                throw e
            } catch (e: Exception) {
                currentCoroutineContext().ensureActive()
                // إذا لم تعد الحالة "جارية" فالمستخدم أوقف المهمة أو حذفها
                if (_queue.value.firstOrNull { it.id == id }?.status != ItemStatus.RUN) return

                log("ERROR [$id] attempt $attempt: ${e.message}")
                if (attempt < MAX_ATTEMPTS) {
                    mutate(id) { it.copy(speed = "", eta = "", info = "فشلت المحاولة $attempt — إعادة المحاولة...") }
                    delay(3000L * attempt)
                    if (_queue.value.firstOrNull { it.id == id }?.status != ItemStatus.RUN) return
                } else {
                    mutate(id, persist = true) {
                        it.copy(
                            status = ItemStatus.FAIL, speed = "", eta = "",
                            info = e.message?.take(80) ?: "فشل التحميل"
                        )
                    }
                }
            }
        }
    }

    /** يجلب العنوان والصورة المصغّرة والمدة بعد الإضافة، ويتجاهل أي فشل بصمت. */
    private fun fetchMetadata(id: Int, url: String) {
        scope.launch {
            try {
                _engineReady.first { it }
                val p = Prober.probeVideo(app, url)
                mutate(id, persist = true) {
                    it.copy(title = p.title, thumbUrl = p.thumbUrl, durationSec = p.durationSec)
                }
            } catch (e: CancellationException) {
                throw e
            } catch (e: Exception) {
                log("Metadata ERROR [$id]: ${e.message}")
            }
        }
    }

    private fun onProgress(id: Int, progress: Float, etaSec: Long, line: String) {
        val pct = (progress / 100f).coerceIn(0f, 1f)
        val spd = extractSpeedFromLine(line)
        val etaStr = formatEta(etaSec)
        if (!line.startsWith("[download]   ")) log(line)
        mutate(id) { cur ->
            if (cur.status == ItemStatus.RUN) {
                cur.copy(
                    progress = pct,
                    speed = if (spd.isNotEmpty()) spd else cur.speed,
                    eta = if (etaStr.isNotEmpty()) etaStr else cur.eta,
                    info = line.take(65)
                )
            } else cur
        }
    }

    private fun nameTemplate(key: String): String = when (key) {
        "uploader" -> "%(uploader).50s - %(title).100s.%(ext)s"
        "index" -> "%(playlist_index&{} - |)s%(title).100s.%(ext)s"
        else -> "%(title).100s.%(ext)s"
    }

    private fun buildRequest(item: QueueItem, outDir: String): YoutubeDLRequest {
        val s = _settings.value
        val req = YoutubeDLRequest(item.url)
        req.addOption("--no-mtime")
        Prober.applyCommon(app, req)
        req.addOption("--embed-metadata")
        req.addOption(if (item.isPlaylist) "--yes-playlist" else "--no-playlist")
        if (item.isPlaylist && item.playlistItems.isNotEmpty()) {
            req.addOption("--playlist-items", item.playlistItems)
        }
        if (s.speedLimit.isNotEmpty()) req.addOption("--limit-rate", s.speedLimit)

        if (!item.isAudio) {
            val h = Regex("^(\\d{3,4})p$").find(item.quality)?.groupValues?.get(1)
            if (h != null) {
                req.addOption("-f", "bv*[height<=$h]+ba/b[height<=$h]/bv*+ba/b")
            } else {
                req.addOption("-f", "bv*+ba/b")
            }
            if (s.preferH264) req.addOption("-S", "vcodec:h264,res,acodec:m4a")
            req.addOption("--merge-output-format", "mp4")
            if (item.subs) {
                req.addOption("--write-subs")
                req.addOption("--write-auto-subs")
                req.addOption("--sub-langs", s.subLangs)
                req.addOption("--embed-subs")
            }
        } else {
            req.addOption("-f", "ba/b")
            req.addOption("-x")
            req.addOption("--audio-format", item.quality.lowercase())
            req.addOption("--audio-quality", "0")
        }

        if (item.embedThumb) req.addOption("--embed-thumbnail")
        if (s.saveThumbFile) req.addOption("--write-thumbnail")
        if (item.embedThumb || s.saveThumbFile) req.addOption("--convert-thumbnails", "jpg")

        if (!item.isPlaylist && (item.clipFrom.isNotEmpty() || item.clipTo.isNotEmpty())) {
            val f = item.clipFrom.ifEmpty { "0" }
            val t = item.clipTo.ifEmpty { "inf" }
            req.addOption("--download-sections", "*$f-$t")
            req.addOption("--force-keyframes-at-cuts")
        }

        req.addOption("-P", outDir)
        req.addOption("-o", nameTemplate(s.nameTemplate))
        return req
    }

    // ───────────────────────── أدوات داخلية ─────────────────────────

    private fun mutate(id: Int, persist: Boolean = false, transform: (QueueItem) -> QueueItem) {
        _queue.update { list -> list.map { if (it.id == id) transform(it) else it } }
        if (persist) persist()
    }

    private fun persist() {
        // نقرأ الحالة وقت التنفيذ، فتكون آخر كتابة هي الأحدث دائمًا
        scope.launch {
            try {
                QueueStore.save(app, _queue.value)
            } catch (_: Exception) {
            }
        }
    }

    private fun playDoneBeep() {
        if (!_settings.value.beepOnDone) return
        try {
            val tg = ToneGenerator(AudioManager.STREAM_NOTIFICATION, 80)
            tg.startTone(ToneGenerator.TONE_PROP_ACK, 200)
            scope.launch {
                delay(500)
                tg.release()
            }
        } catch (_: Exception) {
        }
    }

    private fun formatEta(seconds: Long): String {
        if (seconds <= 0L) return ""
        val h = seconds / 3600
        val m = (seconds % 3600) / 60
        val s = seconds % 60
        return if (h > 0) String.format(Locale.US, "%d:%02d:%02d", h, m, s)
        else String.format(Locale.US, "%02d:%02d", m, s)
    }

    private fun extractSpeedFromLine(line: String): String {
        val idx = line.indexOf("at ")
        if (idx == -1) return ""
        val rest = line.substring(idx + 3).trim()
        val end = rest.indexOfFirst { it == ' ' || it == '\r' || it == '\n' }
        val token = if (end > 0) rest.substring(0, end) else rest
        return if (token.contains("/s")) token else ""
    }
}
