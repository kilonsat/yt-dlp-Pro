package com.ytdlppro.app

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.Checkbox
import androidx.compose.material3.FilterChip
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalClipboardManager
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch

@Composable
fun AddTab(
    form: FormState,
    queueUrls: Set<String>,
    modifier: Modifier,
    onEdited: () -> Unit,
    onResult: (String?, Boolean) -> Unit
) {
    val clipboard = LocalClipboardManager.current
    val scope = rememberCoroutineScope()

    var clipUrl by remember { mutableStateOf<String?>(null) }
    var probing by remember { mutableStateOf(false) }
    var probeError by remember { mutableStateOf<String?>(null) }
    var heights by remember { mutableStateOf<List<HeightOption>?>(null) }
    var entries by remember { mutableStateOf<List<PlaylistEntry>?>(null) }

    // اقتراح رابط من الحافظة (ننتظر قليلًا حتى تحصل النافذة على التركيز، وإلا تمنع أندرويد القراءة)
    LaunchedEffect(Unit) {
        delay(400)
        clipUrl = clipboard.getText()?.text?.let { extractUrl(it) }
    }

    fun setUrl(value: String) {
        form.url = value
        form.playlistItems = ""
        probeError = null
        onEdited()
    }

    fun probeTarget(): String? {
        val u = extractUrl(form.url) ?: form.url.trim()
        return if (isHttpUrl(u)) u else null
    }

    heights?.let { list ->
        HeightsDialog(
            options = list,
            onPick = { h -> form.quality = "${h}p"; heights = null },
            onDismiss = { heights = null }
        )
    }
    entries?.let { list ->
        PlaylistDialog(
            entries = list,
            initial = parseItemRanges(form.playlistItems),
            onConfirm = { sel ->
                form.playlistItems = if (sel.size == list.size) "" else toItemRanges(sel)
                entries = null
            },
            onDismiss = { entries = null }
        )
    }

    val baseQualities = if (form.isAudio) listOf("MP3", "M4A", "FLAC") else listOf("الأفضل", "1080p", "720p", "480p")
    val qualities = if (form.quality !in baseQualities) baseQualities + form.quality else baseQualities

    Column(
        modifier = modifier.verticalScroll(rememberScrollState()),
        verticalArrangement = Arrangement.spacedBy(8.dp)
    ) {
        val suggestion = clipUrl
        if (suggestion != null && suggestion != form.url && suggestion !in queueUrls) {
            Card(modifier = Modifier.fillMaxWidth()) {
                Row(
                    modifier = Modifier.padding(start = 12.dp, end = 4.dp),
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Text(
                        "رابط في الحافظة: $suggestion",
                        maxLines = 1,
                        overflow = TextOverflow.Ellipsis,
                        style = MaterialTheme.typography.bodySmall,
                        modifier = Modifier.weight(1f)
                    )
                    TextButton(onClick = {
                        setUrl(suggestion)
                        clipUrl = null
                    }) { Text("استخدم") }
                }
            }
        }

        Row(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalAlignment = Alignment.CenterVertically) {
            OutlinedTextField(
                value = form.url,
                onValueChange = { setUrl(it) },
                label = { Text("الرابط") },
                singleLine = true,
                modifier = Modifier.weight(1f)
            )
            OutlinedButton(onClick = {
                clipboard.getText()?.text?.trim()?.let {
                    if (it.isNotEmpty()) setUrl(extractUrl(it) ?: it)
                }
            }) { Text("لصق") }
        }

        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            FilterChip(
                selected = !form.isAudio,
                onClick = { form.isAudio = false; form.quality = "الأفضل" },
                label = { Text("فيديو") }
            )
            FilterChip(
                selected = form.isAudio,
                onClick = { form.isAudio = true; form.quality = "MP3" },
                label = { Text("موسيقى") }
            )
            FilterChip(
                selected = form.isClip,
                onClick = { form.isClip = !form.isClip },
                label = { Text("مقتطف") }
            )
        }

        Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
            qualities.forEach { q ->
                FilterChip(selected = form.quality == q, onClick = { form.quality = q }, label = { Text(q) })
            }
        }

        if (!form.isAudio && !form.isPlaylist) {
            OutlinedButton(
                enabled = !probing,
                onClick = {
                    val u = probeTarget()
                    if (u == null) {
                        probeError = "أدخل رابطًا صالحًا أولًا"
                    } else {
                        probeError = null
                        probing = true
                        scope.launch {
                            try {
                                val p = DownloadEngine.probeVideo(u)
                                if (p.heights.isEmpty()) probeError = "لم تُوجد دقّات متاحة لهذا الرابط"
                                else heights = p.heights
                            } catch (e: Exception) {
                                probeError = "تعذر الفحص: ${e.message?.take(60) ?: "خطأ"}"
                            } finally {
                                probing = false
                            }
                        }
                    }
                }
            ) { Text(if (probing) "جاري الفحص..." else "الدقّات المتاحة وأحجامها") }
        }

        if (form.isClip) {
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                OutlinedTextField(
                    value = form.clipFrom,
                    onValueChange = { form.clipFrom = it },
                    label = { Text("من 00:30") },
                    singleLine = true,
                    modifier = Modifier.weight(1f)
                )
                OutlinedTextField(
                    value = form.clipTo,
                    onValueChange = { form.clipTo = it },
                    label = { Text("إلى 01:45") },
                    singleLine = true,
                    modifier = Modifier.weight(1f)
                )
            }
        }

        Row(horizontalArrangement = Arrangement.spacedBy(10.dp), verticalAlignment = Alignment.CenterVertically) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Checkbox(checked = form.isPlaylist, onCheckedChange = { form.isPlaylist = it; form.playlistItems = "" })
                Text("قائمة")
            }
            Row(verticalAlignment = Alignment.CenterVertically) {
                Checkbox(checked = form.embedThumb, onCheckedChange = { form.embedThumb = it })
                Text("صورة")
            }
            Row(verticalAlignment = Alignment.CenterVertically) {
                Checkbox(checked = form.subs, onCheckedChange = { form.subs = it })
                Text("ترجمة")
            }
        }

        if (form.isPlaylist) {
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
                OutlinedButton(
                    enabled = !probing,
                    onClick = {
                        val u = probeTarget()
                        if (u == null) {
                            probeError = "أدخل رابط قائمة تشغيل صالحًا أولًا"
                        } else {
                            probeError = null
                            probing = true
                            scope.launch {
                                try {
                                    val list = DownloadEngine.probePlaylist(u)
                                    if (list.isEmpty()) probeError = "القائمة فارغة" else entries = list
                                } catch (e: Exception) {
                                    probeError = "تعذر جلب القائمة: ${e.message?.take(60) ?: "خطأ"}"
                                } finally {
                                    probing = false
                                }
                            }
                        }
                    }
                ) { Text(if (probing) "جاري الجلب..." else "اختيار عناصر القائمة") }
                if (form.playlistItems.isNotEmpty()) {
                    Text(
                        "المحدد: ${form.playlistItems}",
                        maxLines = 1,
                        overflow = TextOverflow.Ellipsis,
                        style = MaterialTheme.typography.bodySmall,
                        modifier = Modifier.weight(1f)
                    )
                    TextButton(onClick = { form.playlistItems = "" }) { Text("الكل") }
                }
            }
        }

        probeError?.let {
            Text(it, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.error)
        }

        fun submit(startNow: Boolean) {
            val err = DownloadEngine.addItem(
                form.url, form.isAudio, form.quality, form.isPlaylist, form.embedThumb, form.subs,
                if (form.isClip) form.clipFrom else "", if (form.isClip) form.clipTo else "",
                if (form.isPlaylist) form.playlistItems else "",
                startNow
            )
            if (err == null) {
                form.url = ""
                form.playlistItems = ""
            }
            onResult(err, startNow && err == null)
        }

        Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
            Button(onClick = { submit(true) }, modifier = Modifier.weight(1f)) {
                Text("▶ ابدأ التنزيل")
            }
            OutlinedButton(onClick = { submit(false) }, modifier = Modifier.weight(1f)) {
                Text("+ إضافة للقائمة")
            }
        }
    }
}
