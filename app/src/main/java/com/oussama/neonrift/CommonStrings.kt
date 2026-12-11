package com.oussama.neonrift

/** Short texts that were Arabic/English only: "coming soon" toast and the "special" card tag, now in the 12 languages. */
object CommonStrings {
    private val soon = mapOf("ar" to "قريباً", "en" to "Coming soon", "es" to "Próximamente", "zh" to "即将推出", "ja" to "近日公開", "fr" to "Bientôt disponible",
        "pt" to "Em breve", "ru" to "Скоро", "de" to "Demnächst", "id" to "Segera hadir", "hi" to "जल्द आ रहा है", "tr" to "Çok yakında")
    private val special = mapOf("ar" to "خاص", "en" to "SPECIAL", "es" to "ESPECIAL", "zh" to "特殊", "ja" to "スペシャル", "fr" to "SPÉCIAL",
        "pt" to "ESPECIAL", "ru" to "ОСОБОЕ", "de" to "SPEZIAL", "id" to "KHUSUS", "hi" to "विशेष", "tr" to "ÖZEL")
    fun soon(lang: String) = soon[lang] ?: soon.getValue("en")
    fun special(lang: String) = special[lang] ?: special.getValue("en")
}
