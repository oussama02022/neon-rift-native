package com.oussama.neonrift

/** extras.js i18n xp_overdrive / xp_shield / xp_magnet (xFxHud chip names). */
object XFxStrings {
    private val m = mapOf(
        "overdrive" to mapOf("ar" to "تسارع", "en" to "OVERDRIVE", "hi" to "ओवरड्राइव", "tr" to "AŞIRI HIZ", "ja" to "オーバードライブ", "fr" to "SURCHARGE", "es" to "SOBRECARGA", "zh" to "过载", "pt" to "SOBRECARGA", "ru" to "ФОРСАЖ", "de" to "OVERDRIVE", "id" to "OVERDRIVE"),
        "shield" to mapOf("ar" to "درع", "en" to "SHIELD", "hi" to "शील्ड", "tr" to "KALKAN", "ja" to "シールド", "fr" to "BOUCLIER", "es" to "ESCUDO", "zh" to "护盾", "pt" to "ESCUDO", "ru" to "ЩИТ", "de" to "SCHILD", "id" to "PERISAI"),
        "magnet" to mapOf("ar" to "مغناطيس", "en" to "MAGNET", "hi" to "चुंबक", "tr" to "MIKNATIS", "ja" to "マグネット", "fr" to "AIMANT", "es" to "IMÁN", "zh" to "磁铁", "pt" to "ÍMÃ", "ru" to "МАГНИТ", "de" to "MAGNET", "id" to "MAGNET"))
    fun name(kind: String, lang: String): String = m.getValue(kind)[lang] ?: m.getValue(kind).getValue("en")
}
