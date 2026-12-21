package com.ytdlppro.app

import android.app.Notification
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.os.IBinder
import android.os.PowerManager
import androidx.core.app.NotificationCompat
import androidx.core.app.NotificationManagerCompat
import androidx.core.app.ServiceCompat
import androidx.core.content.ContextCompat
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch

/** خدمة أمامية (Foreground) تُبقي العملية حيّة وتعرض تقدّم التنزيل في الإشعارات. */
class DownloadService : Service() {

    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Default)
    private var loopJob: Job? = null
    private var wakeLock: PowerManager.WakeLock? = null

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        Notifier.ensureChannels(this)
        DownloadEngine.init(this)

        if (intent?.action == ACTION_STOP_ALL) DownloadEngine.stopAll()

        ServiceCompat.startForeground(
            this, NOTIF_ID, buildNotification(), ServiceInfo.FOREGROUND_SERVICE_TYPE_DATA_SYNC
        )
        acquireWakeLock()

        loopJob?.cancel()
        loopJob = scope.launch { watch(startId) }
        return START_NOT_STICKY
    }

    private suspend fun watch(startId: Int) {
        val nm = NotificationManagerCompat.from(this)
        var idleTicks = 0
        while (true) {
            if (DownloadEngine.hasWork()) {
                idleTicks = 0
                try {
                    @Suppress("MissingPermission")
                    nm.notify(NOTIF_ID, buildNotification())
                } catch (_: Exception) {
                }
            } else {
                idleTicks++
                if (idleTicks >= 2) break   // نمهل ثانيتين كي لا تتوقف الخدمة بين مهمتين متتاليتين
            }
            delay(1000)
        }
        stopForeground(STOP_FOREGROUND_REMOVE)
        stopSelf(startId)
    }

    private fun buildNotification(): Notification {
        val items = DownloadEngine.queue.value
        val running = items.filter { it.status == ItemStatus.RUN }
        val waiting = items.count { it.status == ItemStatus.WAIT }
        val avg = if (running.isEmpty()) 0 else (running.map { it.progress }.average() * 100).toInt()

        val title = if (running.isNotEmpty()) "جاري التنزيل (${running.size})" else "yt-dlp Pro"
        val text = buildString {
            if (running.isNotEmpty()) {
                append("$avg%")
                running.firstOrNull { it.speed.isNotEmpty() }?.let { append(" · ${it.speed}") }
            }
            if (waiting > 0) {
                if (isNotEmpty()) append(" · ")
                append("في الانتظار: $waiting")
            }
        }.ifEmpty { "جاري التحضير..." }

        val open = PendingIntent.getActivity(
            this, 0,
            Intent(this, MainActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP),
            PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT
        )
        val stop = PendingIntent.getService(
            this, 1,
            Intent(this, DownloadService::class.java).setAction(ACTION_STOP_ALL),
            PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT
        )

        return NotificationCompat.Builder(this, Notifier.CH_PROGRESS)
            .setSmallIcon(android.R.drawable.stat_sys_download)
            .setContentTitle(title)
            .setContentText(text)
            .setProgress(100, avg, running.isEmpty())
            .setOngoing(true)
            .setOnlyAlertOnce(true)
            .setContentIntent(open)
            .addAction(0, "إيقاف الكل", stop)
            .setForegroundServiceBehavior(NotificationCompat.FOREGROUND_SERVICE_IMMEDIATE)
            .build()
    }

    private fun acquireWakeLock() {
        if (wakeLock?.isHeld == true) return
        val pm = getSystemService(Context.POWER_SERVICE) as? PowerManager ?: return
        wakeLock = pm.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "ytdlppro:download").apply {
            setReferenceCounted(false)
            acquire(6 * 60 * 60 * 1000L)
        }
    }

    /** أندرويد 15+: خدمات dataSync لها حد زمني (~6 ساعات)؛ نوقف المهام بدل أن تنهار العملية. */
    override fun onTimeout(startId: Int, fgsType: Int) {
        DownloadEngine.log("انتهت المهلة الزمنية للخدمة (أندرويد 15) — أُوقفت التنزيلات مؤقتًا، اضغط تشغيل للمتابعة")
        DownloadEngine.stopAll()
        stopSelf(startId)
    }

    override fun onDestroy() {
        scope.cancel()
        try {
            if (wakeLock?.isHeld == true) wakeLock?.release()
        } catch (_: Exception) {
        }
        super.onDestroy()
    }

    companion object {
        private const val NOTIF_ID = 42
        const val ACTION_STOP_ALL = "com.ytdlppro.app.STOP_ALL"

        fun ensureRunning(context: Context) {
            try {
                ContextCompat.startForegroundService(context, Intent(context, DownloadService::class.java))
            } catch (e: Exception) {
                DownloadEngine.log("تعذر تشغيل خدمة الخلفية: ${e.message}")
            }
        }
    }
}
