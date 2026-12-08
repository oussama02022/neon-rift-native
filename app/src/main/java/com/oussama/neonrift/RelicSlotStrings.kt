package com.oussama.neonrift

// Generated from the original i18n (relic_permanent_slots / relic_slot_empty).
object RelicSlotStrings {
    private val d = mapOf(
        "ar" to ("الخانات الدائمة" to "فارغة"), "en" to ("Permanent Slots" to "Empty"), "de" to ("Permanente Slots" to "Leer"),
        "id" to ("Slot Permanen" to "Kosong"), "ja" to ("永続スロット" to "空"), "fr" to ("Emplacements Permanents" to "Vide"),
        "pt" to ("Slots Permanentes" to "Vazio"), "ru" to ("Постоянные Слоты" to "Пусто"), "es" to ("Ranuras Permanentes" to "Vacía"),
        "zh" to ("永久槽位" to "空"), "hi" to ("स्थायी स्लॉट" to "खाली"), "tr" to ("Kalıcı Yuvalar" to "Boş")
    )
    fun title(lang: String) = (d[lang] ?: d["en"]!!).first
    fun empty(lang: String) = (d[lang] ?: d["en"]!!).second
}
