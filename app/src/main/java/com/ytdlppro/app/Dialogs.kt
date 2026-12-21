package com.ytdlppro.app

import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.Checkbox
import androidx.compose.material3.FilterChip
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalClipboardManager
import androidx.compose.ui.text.AnnotatedString
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

@Composable
fun SettingsDialog(
    settings: AppSettings,
    onSave: (AppSettings) -> Unit,
    onOpenTerminal: () -> Unit,
    hasCookies: Boolean,
    onImportCookies: () -> Unit,
    onDeleteCookies: () -> Unit,
    onDismiss: () -> Unit
) {
    var tempLimit by remember(settings) { mutableStateOf(settings.speedLimit) }
    var tempPar by remember(settings) { mutableIntStateOf(settings.parallelCount) }
    var tempH264 by remember(settings) { mutableStateOf(settings.preferH264) }
    var tempSaveThumb by remember(settings) { mutableStateOf(settings.saveThumbFile) }
    var tempBeep by remember(settings) { mutableStateOf(settings.beepOnDone) }
    var tempAutoUpd by remember(settings) { mutableStateOf(settings.autoUpdate) }
    var tempWifi by remember(settings) { mutableStateOf(settings.wifiOnly) }
    var tempLangs by remember(settings) { mutableStateOf(settings.subLangs) }
    var tempTemplate by remember(settings) { mutableStateOf(settings.nameTemplate) }
    var tempFolder by remember(settings) { mutableStateOf(settings.saveFolder) }

    val limits = listOf(
        "" to "غير محدود",
        "256K" to "256 KB/s",
        "512K" to "512 KB/s",
        "1M" to "1 MB/s",
        "2M" to "2 MB/s",
        "5M" to "5 MB/s"
    )
    val templates = listOf(
        "title" to "العنوان",
        "uploader" to "القناة - العنوان",
        "index" to "رقم القائمة - العنوان"
    )

    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text("الإعدادات") },
        text = {
            Column(
                modifier = Modifier.verticalScroll(rememberScrollState()),
                verticalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                Text("الحد من سرعة التنزيل", style = MaterialTheme.typography.labelLarge)
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    limits.take(3).forEach { (code, label) ->
                        FilterChip(
                            selected = tempLimit == code,
                            onClick = { tempLimit = code },
                            label = { Text(label, fontSize = 12.sp) }
                        )
                    }
                }
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    limits.drop(3).forEach { (code, label) ->
                        FilterChip(
                            selected = tempLimit == code,
                            onClick = { tempLimit = code },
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
                    Checkbox(checked = tempWifi, onCheckedChange = { tempWifi = it })
                    Text("التنزيل عبر Wi-Fi فقط (عند بدء كل ملف)")
                }
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Checkbox(checked = tempAutoUpd, onCheckedChange = { tempAutoUpd = it })
                    Text("تحديث yt-dlp تلقائيًا (مرة يوميًا كحد أقصى)")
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

                Text("تسمية الملفات", style = MaterialTheme.typography.labelLarge)
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    templates.forEach { (code, label) ->
                        FilterChip(
                            selected = tempTemplate == code,
                            onClick = { tempTemplate = code },
                            label = { Text(label, fontSize = 11.sp) }
                        )
                    }
                }
                OutlinedTextField(
                    value = tempFolder,
                    onValueChange = { tempFolder = it },
                    label = { Text("مجلد الحفظ داخل التنزيلات") },
                    singleLine = true,
                    modifier = Modifier.fillMaxWidth()
                )
                OutlinedTextField(
                    value = tempLangs,
                    onValueChange = { tempLangs = it },
                    label = { Text("لغات الترجمة (مثال: ar.*,en.*)") },
                    singleLine = true,
                    modifier = Modifier.fillMaxWidth()
                )

                HorizontalDivider()

                Text("ملف Cookies: ${if (hasCookies) "مُستورد" else "غير مُستورد"}", style = MaterialTheme.typography.labelLarge)
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    OutlinedButton(onClick = onImportCookies) { Text("استيراد cookies.txt") }
                    if (hasCookies) TextButton(onClick = onDeleteCookies) { Text("حذف") }
                }
                Text(
                    "للمحتوى الذي يتطلب تسجيل دخول. الملف يمنح وصولًا إلى حسابك، ويُخزَّن داخل التطبيق فقط.",
                    style = MaterialTheme.typography.bodySmall
                )

                HorizontalDivider()

                OutlinedButton(
                    onClick = onOpenTerminal,
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Text("فتح Terminal (سجل العمليات والأخطاء)")
                }
            }
        },
        confirmButton = {
            Button(onClick = {
                onSave(
                    AppSettings(
                        speedLimit = tempLimit,
                        parallelCount = tempPar,
                        preferH264 = tempH264,
                        saveThumbFile = tempSaveThumb,
                        beepOnDone = tempBeep,
                        autoUpdate = tempAutoUpd,
                        wifiOnly = tempWifi,
                        subLangs = tempLangs,
                        nameTemplate = tempTemplate,
                        saveFolder = tempFolder
                    )
                )
            }) { Text("حفظ") }
        },
        dismissButton = {
            TextButton(onClick = onDismiss) { Text("إلغاء") }
        }
    )
}

@Composable
fun HeightsDialog(options: List<HeightOption>, onPick: (Int) -> Unit, onDismiss: () -> Unit) {
    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text("اختر الدقّة") },
        text = {
            LazyColumn(modifier = Modifier.heightIn(max = 360.dp)) {
                items(options, key = { it.height }) { o ->
                    TextButton(onClick = { onPick(o.height) }, modifier = Modifier.fillMaxWidth()) {
                        Text("${o.height}p" + if (o.sizeBytes > 0) "  —  ≈ ${formatSize(o.sizeBytes)}" else "")
                    }
                }
            }
        },
        confirmButton = {},
        dismissButton = { TextButton(onClick = onDismiss) { Text("إلغاء") } }
    )
}

@Composable
fun PlaylistDialog(
    entries: List<PlaylistEntry>,
    initial: Set<Int>,
    onConfirm: (Set<Int>) -> Unit,
    onDismiss: () -> Unit
) {
    var selected by remember { mutableStateOf(if (initial.isEmpty()) entries.map { it.index }.toSet() else initial) }

    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text("اختر عناصر القائمة") },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
                    TextButton(onClick = { selected = entries.map { it.index }.toSet() }) { Text("تحديد الكل") }
                    TextButton(onClick = { selected = emptySet() }) { Text("إلغاء التحديد") }
                }
                Text("المحدد: ${selected.size} من ${entries.size}", style = MaterialTheme.typography.bodySmall)
                LazyColumn(modifier = Modifier.heightIn(max = 340.dp)) {
                    items(entries, key = { it.index }) { e ->
                        val checked = e.index in selected
                        val toggle = { selected = if (checked) selected - e.index else selected + e.index }
                        Row(
                            modifier = Modifier.fillMaxWidth().clickable { toggle() },
                            verticalAlignment = Alignment.CenterVertically
                        ) {
                            Checkbox(checked = checked, onCheckedChange = { toggle() })
                            val dur = formatDuration(e.durationSec)
                            Text(
                                "${e.index}. ${e.title}" + if (dur.isNotEmpty()) " ($dur)" else "",
                                maxLines = 2,
                                overflow = TextOverflow.Ellipsis,
                                style = MaterialTheme.typography.bodySmall
                            )
                        }
                    }
                }
            }
        },
        confirmButton = {
            Button(enabled = selected.isNotEmpty(), onClick = { onConfirm(selected) }) { Text("تأكيد") }
        },
        dismissButton = { TextButton(onClick = onDismiss) { Text("إلغاء") } }
    )
}

@Composable
fun TerminalDialog(
    logs: List<String>,
    onClear: () -> Unit,
    onClose: () -> Unit
) {
    val clipboard = LocalClipboardManager.current
    AlertDialog(
        onDismissRequest = onClose,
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
                        text = if (logs.isEmpty()) "لا توجد سجلات بعد..." else logs.joinToString("\n"),
                        color = Color(0xFF4ADE80),
                        fontFamily = FontFamily.Monospace,
                        fontSize = 11.sp,
                        lineHeight = 15.sp
                    )
                }
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    OutlinedButton(onClick = {
                        clipboard.setText(AnnotatedString(logs.joinToString("\n")))
                    }) { Text("نسخ السجل") }
                    OutlinedButton(onClick = onClear) { Text("مسح") }
                }
            }
        },
        confirmButton = {
            Button(onClick = onClose) { Text("إغلاق") }
        }
    )
}
