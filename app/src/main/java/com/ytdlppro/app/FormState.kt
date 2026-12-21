package com.ytdlppro.app

import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.saveable.listSaver
import androidx.compose.runtime.setValue

/** حالة نموذج الإضافة؛ مرفوعة للأعلى كي لا تضيع عند التنقل بين التبويبات أو تدوير الشاشة. */
class FormState(
    url: String = "",
    isAudio: Boolean = false,
    quality: String = "الأفضل",
    isClip: Boolean = false,
    clipFrom: String = "",
    clipTo: String = "",
    isPlaylist: Boolean = false,
    embedThumb: Boolean = true,
    subs: Boolean = false,
    playlistItems: String = ""
) {
    var url by mutableStateOf(url)
    var isAudio by mutableStateOf(isAudio)
    var quality by mutableStateOf(quality)
    var isClip by mutableStateOf(isClip)
    var clipFrom by mutableStateOf(clipFrom)
    var clipTo by mutableStateOf(clipTo)
    var isPlaylist by mutableStateOf(isPlaylist)
    var embedThumb by mutableStateOf(embedThumb)
    var subs by mutableStateOf(subs)
    var playlistItems by mutableStateOf(playlistItems)

    companion object {
        val Saver = listSaver<FormState, Any>(
            save = {
                listOf(
                    it.url, it.isAudio, it.quality, it.isClip, it.clipFrom,
                    it.clipTo, it.isPlaylist, it.embedThumb, it.subs, it.playlistItems
                )
            },
            restore = {
                FormState(
                    url = it[0] as String,
                    isAudio = it[1] as Boolean,
                    quality = it[2] as String,
                    isClip = it[3] as Boolean,
                    clipFrom = it[4] as String,
                    clipTo = it[5] as String,
                    isPlaylist = it[6] as Boolean,
                    embedThumb = it[7] as Boolean,
                    subs = it[8] as Boolean,
                    playlistItems = it[9] as String
                )
            }
        )
    }
}
