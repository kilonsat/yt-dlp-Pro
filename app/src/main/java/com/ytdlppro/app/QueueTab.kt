package com.ytdlppro.app

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.material3.Button
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp

@Composable
fun QueueTab(items: List<QueueItem>, engineReady: Boolean, modifier: Modifier) {
    Column(modifier = modifier, verticalArrangement = Arrangement.spacedBy(8.dp)) {
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Button(enabled = engineReady && items.isNotEmpty(), onClick = { DownloadEngine.startAll() }) {
                Text("بدء الكل")
            }
            OutlinedButton(enabled = items.isNotEmpty(), onClick = { DownloadEngine.stopAll() }) {
                Text("إيقاف الكل")
            }
        }
        if (items.isEmpty()) {
            Text("لا توجد عناصر في القائمة. أضف رابطًا من تبويب «تنزيل».")
        }
        LazyColumn(modifier = Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            items(items, key = { it.id }) { item ->
                ItemCard(item = item, engineReady = engineReady)
            }
        }
    }
}

@Composable
fun HistoryTab(items: List<QueueItem>, modifier: Modifier) {
    Column(modifier = modifier, verticalArrangement = Arrangement.spacedBy(8.dp)) {
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            OutlinedButton(enabled = items.isNotEmpty(), onClick = { DownloadEngine.clearHistory() }) {
                Text("مسح السجل")
            }
        }
        if (items.isEmpty()) {
            Text("لا توجد تنزيلات مكتملة بعد.")
        }
        LazyColumn(modifier = Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            items(items, key = { it.id }) { item ->
                ItemCard(item = item, engineReady = true)
            }
        }
    }
}
