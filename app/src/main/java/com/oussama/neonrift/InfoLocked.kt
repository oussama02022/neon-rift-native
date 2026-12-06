package com.oussama.neonrift

/** i18n info_locked_hint / info_locked_hint_boss (info.js locked cards). */
object InfoLocked {
    private val m = mapOf(
        "ar" to arrayOf("غير مكتشف بعد", "لم يُكتشف بعد"),
        "en" to arrayOf("Not discovered yet", "Not discovered yet"),
        "de" to arrayOf("Noch nicht entdeckt", "Noch nicht entdeckt"),
        "id" to arrayOf("Belum ditemukan", "Belum ditemukan"),
        "es" to arrayOf("Aún no descubierto", "Aún no descubierto"),
        "zh" to arrayOf("尚未发现", "尚未发现"),
        "hi" to arrayOf("अभी खोजा नहीं गया", "अभी खोजा नहीं गया"),
        "tr" to arrayOf("Henüz keşfedilmedi", "Henüz keşfedilmedi"),
        "ja" to arrayOf("未発見", "未発見"),
        "fr" to arrayOf("Pas encore découvert", "Pas encore découvert"),
        "pt" to arrayOf("Ainda não descoberto", "Ainda não descoberto"),
        "ru" to arrayOf("Ещё не обнаружено", "Ещё не обнаружено"),
    )
    fun enemy(lang: String) = (m[lang] ?: m.getValue("en"))[0]
    fun boss(lang: String) = (m[lang] ?: m.getValue("en"))[1]
}
