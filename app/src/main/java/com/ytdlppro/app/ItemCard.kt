package com.ytdlppro.app

import android.widget.Toast
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import coil.compose.AsyncImage

@Composable
fun Thumb(url: String, modifier: Modifier) {
    Box(
        modifier = modifier
            .clip(RoundedCornerShape(8.dp))
            .background(MaterialTheme.colorScheme.surfaceVariant),
        contentAlignment = Alignment.Center
    ) {
        if (url.isNotEmpty()) {
            AsyncImage(
                model = url,
                contentDescription = null,
                contentScale = ContentScale.Crop,
                modifier = Modifier.fillMaxSize()
            )
        } else {
            Text("▶", color = MaterialTheme.colorScheme.onSurfaceVariant)
        }
    }
}

@Composable
fun ItemCard(item: QueueItem, engineReady: Boolean) {
    val context = LocalContext.current
    var confirmDelete by remember { mutableStateOf(false) }
    val isDone = item.status == ItemStatus.DONE

    fun toastIfError(msg: String?) {
        if (msg != null) Toast.makeText(context, msg, Toast.LENGTH_SHORT).show()
    }

    if (confirmDelete) {
        AlertDialog(
            onDismissRequest = { confirmDelete = false },
            title = { Text("حذف") },
            text = { Text("هل تريد حذف الملف من الجهاز أيضًا؟") },
            confirmButton = {
                Button(onClick = {
                    DownloadEngine.removeItem(item.id, deleteFile = true)
                    confirmDelete = false
                }) { Text("حذف الملف والسجل") }
            },
            dismissButton = {
                TextButton(onClick = {
                    DownloadEngine.removeItem(item.id)
                    confirmDelete = false
                }) { Text("السجل فقط") }
            }
        )
    }

    Card(modifier = Modifier.fillMaxWidth()) {
        Column(modifier = Modifier.padding(10.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
            Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                Thumb(item.thumbUrl, Modifier.size(width = 96.dp, height = 64.dp))
                Column(modifier = Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                    Text(
                        item.title.ifEmpty { item.url },
                        maxLines = 2,
                        overflow = TextOverflow.Ellipsis,
                        style = MaterialTheme.typography.titleSmall
                    )
                    val dur = formatDuration(item.durationSec)
                    Text(
                        "${if (item.isAudio) "موسيقى" else "فيديو"} · ${item.quality} · ${item.status.label}" +
                            if (dur.isNotEmpty()) " · $dur" else "",
                        style = MaterialTheme.typography.bodySmall
                    )
                }
            }

            if (!isDone) {
                Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
                    Text(
                        if (item.speed.isNotEmpty()) "السرعة: ${item.speed}" else "السرعة: --",
                        style = MaterialTheme.typography.labelSmall
                    )
                    Text(
                        if (item.eta.isNotEmpty()) "المتبقي: ${item.eta}" else "المتبقي: --",
                        style = MaterialTheme.typography.labelSmall
                    )
                    Text("${(item.progress * 100).toInt()}%", style = MaterialTheme.typography.labelSmall)
                }
                if (item.info.isNotEmpty()) {
                    Text(item.info, maxLines = 1, style = MaterialTheme.typography.labelSmall)
                }
                LinearProgressIndicator(progress = { item.progress }, modifier = Modifier.fillMaxWidth())
            }

            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                if (isDone) {
                    OutlinedButton(onClick = { toastIfError(FileActions.open(context, item)) }) { Text("فتح") }
                    OutlinedButton(onClick = { toastIfError(FileActions.share(context, item)) }) { Text("مشاركة") }
                    TextButton(onClick = { confirmDelete = true }) { Text("حذف") }
                } else {
                    if (item.status == ItemStatus.RUN) {
                        OutlinedButton(onClick = { DownloadEngine.stopItem(item.id) }) { Text("إيقاف") }
                    } else {
                        Button(enabled = engineReady, onClick = { DownloadEngine.startItem(item.id) }) { Text("تشغيل") }
                    }
                    TextButton(onClick = { DownloadEngine.removeItem(item.id) }) { Text("حذف") }
                }
            }
        }
    }
}
