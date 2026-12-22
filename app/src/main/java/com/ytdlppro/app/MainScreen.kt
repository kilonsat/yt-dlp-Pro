package com.ytdlppro.app

import android.Manifest
import android.content.pm.PackageManager
import android.os.Build
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.NavigationBar
import androidx.compose.material3.NavigationBarItem
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import androidx.core.content.ContextCompat

@Composable
fun MainScreen() {
    val context = LocalContext.current

    val queue by DownloadEngine.queue.collectAsState()
    val logs by DownloadEngine.logs.collectAsState()
    val engineReady by DownloadEngine.engineReady.collectAsState()
    val isUpdating by DownloadEngine.isUpdating.collectAsState()
    val statusMsg by DownloadEngine.statusText.collectAsState()
    val settings by DownloadEngine.settings.collectAsState()
    val sharedUrl by ShareInbox.pendingUrl.collectAsState()
    val hasCookies by DownloadEngine.hasCookies.collectAsState()

    val form = rememberSaveable(saver = FormState.Saver) { FormState() }
    var tab by rememberSaveable { mutableIntStateOf(0) }
    var showSettings by rememberSaveable { mutableStateOf(false) }
    var showTerminal by rememberSaveable { mutableStateOf(false) }
    var errorMsg by remember { mutableStateOf<String?>(null) }
    var noticeMsg by remember { mutableStateOf<String?>(null) }

    val active = queue.filter { it.status != ItemStatus.DONE }
    val done = queue.filter { it.status == ItemStatus.DONE }.asReversed()

    val cookiePicker = rememberLauncherForActivityResult(
        ActivityResultContracts.OpenDocument()
    ) { uri -> if (uri != null) DownloadEngine.importCookies(uri) }

    // الأذونات: الإشعارات (أندرويد 13+) والتخزين (أندرويد 9 وما دون)
    val permLauncher = rememberLauncherForActivityResult(
        ActivityResultContracts.RequestMultiplePermissions()
    ) { }
    LaunchedEffect(Unit) {
        val needed = mutableListOf<String>()
        if (Build.VERSION.SDK_INT >= 33) needed.add(Manifest.permission.POST_NOTIFICATIONS)
        if (Build.VERSION.SDK_INT <= 28) needed.add(Manifest.permission.WRITE_EXTERNAL_STORAGE)
        val missing = needed.filter {
            ContextCompat.checkSelfPermission(context, it) != PackageManager.PERMISSION_GRANTED
        }
        if (missing.isNotEmpty()) permLauncher.launch(missing.toTypedArray())
    }

    // رابط مُستلَم من قائمة المشاركة في تطبيق آخر
    LaunchedEffect(sharedUrl) {
        val u = sharedUrl
        if (u != null) {
            form.url = u
            tab = 0
            errorMsg = null
            noticeMsg = "تم استلام الرابط — اختر فيديو أو موسيقى ثم أضفه"
            ShareInbox.pendingUrl.value = null
        }
    }

    if (showSettings) {
        SettingsDialog(
            settings = settings,
            onSave = {
                DownloadEngine.updateSettings(it)
                showSettings = false
            },
            onOpenTerminal = { showTerminal = true },
            hasCookies = hasCookies,
            onImportCookies = { cookiePicker.launch(arrayOf("*/*")) },
            onDeleteCookies = { DownloadEngine.deleteCookies() },
            onDismiss = { showSettings = false }
        )
    }
    if (showTerminal) {
        TerminalDialog(
            logs = logs,
            onClear = { DownloadEngine.clearLogs() },
            onClose = { showTerminal = false }
        )
    }

    Scaffold(
        bottomBar = {
            NavigationBar {
                NavigationBarItem(
                    selected = tab == 0, onClick = { tab = 0 },
                    icon = { Text("＋") }, label = { Text("تنزيل") }
                )
                NavigationBarItem(
                    selected = tab == 1, onClick = { tab = 1 },
                    icon = { Text(if (active.isEmpty()) "☰" else "${active.size}") },
                    label = { Text("القائمة") }
                )
                NavigationBarItem(
                    selected = tab == 2, onClick = { tab = 2 },
                    icon = { Text("✓") }, label = { Text("السجل") }
                )
            }
        }
    ) { inner ->
        Column(
            modifier = Modifier
                .fillMaxSize()
                .padding(inner)
                .imePadding()
                .padding(horizontal = 14.dp),
            verticalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            Row(
                modifier = Modifier.fillMaxWidth().padding(top = 8.dp),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text("yt-dlp Pro", style = MaterialTheme.typography.headlineSmall)
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    OutlinedButton(onClick = { showSettings = true }) { Text("الإعدادات") }
                    OutlinedButton(
                        enabled = engineReady && !isUpdating,
                        onClick = { DownloadEngine.runUpdate(isAuto = false) }
                    ) {
                        Text(if (isUpdating) "جاري..." else "تحديث")
                    }
                }
            }

            val msg = errorMsg ?: noticeMsg ?: statusMsg
            Text(
                text = msg,
                style = MaterialTheme.typography.bodySmall,
                color = if (errorMsg != null) MaterialTheme.colorScheme.error
                else MaterialTheme.colorScheme.primary
            )

            when (tab) {
                0 -> AddTab(
                    form = form,
                    queueUrls = queue.map { it.url }.toSet(),
                    modifier = Modifier.weight(1f),
                    onEdited = { errorMsg = null; noticeMsg = null },
                    onResult = { err, started ->
                        if (err == null) {
                            errorMsg = null
                            noticeMsg = if (started) "بدأ التنزيل" else "تمت الإضافة إلى القائمة"
                            if (started) tab = 1   // نعرض التقدّم مباشرة
                        } else {
                            noticeMsg = null
                            errorMsg = err
                        }
                    }
                )
                1 -> QueueTab(items = active, engineReady = engineReady, modifier = Modifier.weight(1f))
                else -> HistoryTab(items = done, modifier = Modifier.weight(1f))
            }
        }
    }
}
