package com.oussama.neonrift

import android.content.Context

/** save.js hasSave/saveGame/clearSave for the endless run. Prefs "neon_runsave"; the text comes from the native core. */
object RunSaveStore {
    private fun p(c: Context) = c.getSharedPreferences("neon_runsave", Context.MODE_PRIVATE)
    fun has(c: Context) = p(c).getString("run", null)?.isNotEmpty() == true
    fun save(c: Context, text: String) { if (text.isNotEmpty()) p(c).edit().putString("run", text).apply() }
    fun clear(c: Context) { p(c).edit().remove("run").apply() }
    fun text(c: Context): String? = p(c).getString("run", null)
}

/** The word "continue" from the original i18n (12 languages). */
object ContinueStrings {
    private val d = mapOf("ar" to "متابعة", "en" to "Continue", "es" to "Continuar", "zh" to "继续", "ja" to "続ける", "fr" to "Continuer", "pt" to "Continuar", "ru" to "Продолжить", "de" to "Weiter", "id" to "Lanjut", "hi" to "जारी रखें", "tr" to "Devam Et")
    fun t(lang: String) = d[lang] ?: d.getValue("en")
}
