package com.oussama.neonrift

// gameover.js _doubleRewardLabel (i18n key doubleReward, 12 languages from i18n_final.js).
object DoubleRewardStrings {
    private val data = mapOf(
        "ar" to "ضاعف الشظايا ×2",
        "en" to "Double Shards ×2",
        "es" to "Duplicar fragmentos ×2",
        "zh" to "碎片翻倍 ×2",
        "ja" to "シャード2倍 ×2",
        "fr" to "Doubler les éclats ×2",
        "pt" to "Dobrar fragmentos ×2",
        "ru" to "Удвоить осколки ×2",
        "de" to "Splitter verdoppeln ×2",
        "id" to "Gandakan Pecahan ×2",
        "hi" to "शार्ड्स दोगुने ×2",
        "tr" to "Parçaları ikiye katla ×2"
    )
    fun t(lang: String): String = data[lang] ?: data.getValue("en")
}
