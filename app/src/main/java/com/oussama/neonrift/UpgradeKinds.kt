package com.oussama.neonrift

/** levelup.js card tag (permanent / temporary / nuke / rare / perk) and rarity value bonus; strings from the i18n_*.js files (permanent, temporary, kind_nuke, kind_rare; kind_perk exists only in ar/en, others fall back to SPECIAL). */
object UpgradeKinds {
    private val t = mapOf(
        "ar" to arrayOf("دائم", "مؤقت", "نوك", "نادر"),
        "en" to arrayOf("Permanent", "Temporary", "NUKE", "RARE"),
        "de" to arrayOf("Permanent", "Temporär", "NUKE", "SELTEN"),
        "id" to arrayOf("Permanen", "Sementara", "NUKE", "LANGKA"),
        "es" to arrayOf("Permanente", "Temporal", "NUKE", "RARO"),
        "zh" to arrayOf("永久", "临时", "核弹", "稀有"),
        "hi" to arrayOf("स्थायी", "अस्थायी", "न्यूक", "दुर्लभ"),
        "tr" to arrayOf("Kalıcı", "Geçici", "NÜKLEER", "NADİR"),
        "ja" to arrayOf("永続", "一時的", "核", "レア"),
        "fr" to arrayOf("Permanent", "Temporaire", "NUKE", "RARE"),
        "pt" to arrayOf("Permanente", "Temporário", "NUKE", "RARO"),
        "ru" to arrayOf("Постоянное", "Временное", "ЯДЕРКА", "РЕДКОЕ"),
    )
    /** RARITY_VALUE_BONUS in percent for common/rare/epic/legendary. */
    val bonusPct = intArrayOf(0, 3, 6, 10)
    fun kindOf(id: String) = when (id) {
        "pierce", "lifesteal", "explosive", "homing", "regen", "xpboost" -> "temp"
        "nuke_rate", "nuke_range", "nuke_power", "nuke_multi" -> "nuke"
        "streak", "brainchip", "plating", "adrenaline", "blades", "scavenger", "surge", "orbmagnet", "luck" -> "perk"
        "double_pick" -> "rare"
        else -> "permanent"
    }
    fun label(lang: String, id: String): String {
        val a = t[lang] ?: t.getValue("en")
        return when (kindOf(id)) { "temp" -> a[1]; "nuke" -> a[2]; "rare" -> a[3]; "perk" -> if (lang == "ar") "خاص" else "SPECIAL"; else -> a[0] }
    }
    /** Tag colour: temp and rare gold, others cyan. */
    fun color(id: String) = when (kindOf(id)) { "temp", "rare" -> 0xFFFFD166.toInt(); else -> 0xFF52F7FF.toInt() }
}
