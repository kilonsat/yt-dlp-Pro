package com.ytdlppro.app

import android.content.Context

object SettingsStore {
    private const val PREFS_NAME = "ytdlp_pro_prefs"

    private fun prefs(context: Context) =
        context.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)

    fun load(context: Context): AppSettings {
        val sp = prefs(context)
        return AppSettings(
            speedLimit = sp.getString("speedLimit", "") ?: "",
            parallelCount = sp.getInt("parallelCount", 2).coerceIn(1, 6),
            preferH264 = sp.getBoolean("preferH264", false),
            saveThumbFile = sp.getBoolean("saveThumbFile", false),
            beepOnDone = sp.getBoolean("beepOnDone", true),
            autoUpdate = sp.getBoolean("autoUpdate", true),
            wifiOnly = sp.getBoolean("wifiOnly", false),
            subLangs = sanitizeLangs(sp.getString("subLangs", DEFAULT_SUB_LANGS) ?: DEFAULT_SUB_LANGS),
            nameTemplate = sp.getString("nameTemplate", "title") ?: "title",
            saveFolder = sanitizeFolder(sp.getString("saveFolder", "YtDlpPro") ?: "YtDlpPro")
        )
    }

    fun save(context: Context, s: AppSettings) {
        prefs(context).edit()
            .putString("speedLimit", s.speedLimit)
            .putInt("parallelCount", s.parallelCount)
            .putBoolean("preferH264", s.preferH264)
            .putBoolean("saveThumbFile", s.saveThumbFile)
            .putBoolean("beepOnDone", s.beepOnDone)
            .putBoolean("autoUpdate", s.autoUpdate)
            .putBoolean("wifiOnly", s.wifiOnly)
            .putString("subLangs", s.subLangs)
            .putString("nameTemplate", s.nameTemplate)
            .putString("saveFolder", s.saveFolder)
            .apply()
    }

    fun lastUpdate(context: Context): Long = prefs(context).getLong("lastUpdateMs", 0L)

    fun setLastUpdate(context: Context, ms: Long) {
        prefs(context).edit().putLong("lastUpdateMs", ms).apply()
    }
}
