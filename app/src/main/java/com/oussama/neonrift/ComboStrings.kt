package com.oussama.neonrift

/** i18n combo_label / combo_milestone (systems/i18n*.js). */
object ComboStrings {
    private val label = mapOf("ar" to "كومبو", "en" to "COMBO", "es" to "COMBO", "zh" to "连击", "ja" to "コンボ", "fr" to "COMBO", "pt" to "COMBO",
        "ru" to "КОМБО", "de" to "COMBO", "id" to "KOMBO", "hi" to "कॉम्बो", "tr" to "KOMBO")
    private val milestone = mapOf("ar" to "كومبو ×{n}!", "en" to "COMBO ×{n}!", "es" to "¡COMBO ×{n}!", "zh" to "×{n} 连击！", "ja" to "×{n} コンボ！",
        "fr" to "COMBO ×{n} !", "pt" to "COMBO ×{n}!", "ru" to "КОМБО ×{n}!", "de" to "COMBO ×{n}!", "id" to "KOMBO ×{n}!", "hi" to "कॉम्बो ×{n}!", "tr" to "KOMBO ×{n}!")
    fun label(lang: String) = label[lang] ?: label.getValue("en")
    fun milestone(lang: String, n: Int, bonus: Int) = (milestone[lang] ?: milestone.getValue("en")).replace("{n}", n.toString()) + "  +" + bonus + " XP"
}
