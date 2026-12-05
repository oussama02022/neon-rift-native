package com.oussama.neonrift

// levelup.js reroll button texts (i18n; missing keys fall back to English).
object RerollStrings {
    private val data = mapOf(
        "ar" to mapOf("levelup_reroll" to "إعادة", "levelup_reroll_used" to "استُخدم", "levelup_reroll_luck" to "إعادة مجانية (حظ)", "levelup_reroll_ad" to "إعادة (إعلان)"),
        "en" to mapOf("levelup_reroll" to "Reroll", "levelup_reroll_used" to "Used", "levelup_reroll_luck" to "Free reroll (Luck)", "levelup_reroll_ad" to "Reroll (Ad)"),
        "es" to mapOf("levelup_reroll" to "Relanzar", "levelup_reroll_used" to "Usado"),
        "zh" to mapOf("levelup_reroll" to "重掷", "levelup_reroll_used" to "已使用"),
        "ja" to mapOf("levelup_reroll" to "リロール", "levelup_reroll_used" to "使用済み"),
        "fr" to mapOf("levelup_reroll" to "Relancer", "levelup_reroll_used" to "Utilisé"),
        "pt" to mapOf("levelup_reroll" to "Rerrolar", "levelup_reroll_used" to "Usado"),
        "ru" to mapOf("levelup_reroll" to "Переброс", "levelup_reroll_used" to "Использовано"),
        "de" to mapOf("levelup_reroll" to "Neu würfeln", "levelup_reroll_used" to "Benutzt"),
        "id" to mapOf("levelup_reroll" to "Acak Ulang", "levelup_reroll_used" to "Terpakai"),
        "hi" to mapOf("levelup_reroll" to "रीरोल", "levelup_reroll_used" to "इस्तेमाल हुआ"),
        "tr" to mapOf("levelup_reroll" to "Yenile", "levelup_reroll_used" to "Kullanıldı")
    )
    fun t(lang: String, key: String): String = data[lang]?.get(key) ?: data["en"]?.get(key) ?: key
}
