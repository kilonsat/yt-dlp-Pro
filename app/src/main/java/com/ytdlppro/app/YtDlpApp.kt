package com.ytdlppro.app

import android.app.Application

class YtDlpApp : Application() {
    override fun onCreate() {
        super.onCreate()
        Notifier.ensureChannels(this)
        DownloadEngine.init(this)
    }
}
