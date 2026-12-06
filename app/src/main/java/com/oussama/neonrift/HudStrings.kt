package com.oussama.neonrift

/** i18n keys hudHp, hudXp, hudLevel, hudWave and choose (levelup subtitle) for the 12 languages of the original (js/systems/i18n_*.js). */
object HudStrings {
    private val t = mapOf(
        "ar" to arrayOf("نقاط الحياة", "خبرة", "المستوى", "الموجة", "اختر تطويرًا واحدًا"),
        "en" to arrayOf("HP", "XP", "LEVEL", "WAVE", "Choose one upgrade"),
        "de" to arrayOf("HP", "XP", "LEVEL", "WELLE", "Wähle ein Upgrade"),
        "id" to arrayOf("HP", "XP", "LEVEL", "GELOMBANG", "Pilih satu peningkatan"),
        "es" to arrayOf("HP", "XP", "NIVEL", "OLEADA", "Elige una mejora"),
        "zh" to arrayOf("生命", "经验", "等级", "波次", "选择一项升级"),
        "hi" to arrayOf("HP", "XP", "लेवल", "वेव", "एक अपग्रेड चुनें"),
        "tr" to arrayOf("CAN", "XP", "SEVİYE", "DALGA", "Bir yükseltme seç"),
        "ja" to arrayOf("HP", "経験値", "レベル", "ウェーブ", "アップグレードを選択"),
        "fr" to arrayOf("HP", "XP", "NIVEAU", "VAGUE", "Choisissez une amélioration"),
        "pt" to arrayOf("HP", "XP", "NÍVEL", "ONDA", "Escolha uma melhoria"),
        "ru" to arrayOf("HP", "ОПЫТ", "УРОВЕНЬ", "ВОЛНА", "Выберите улучшение"),
    )
    private fun row(lang: String) = t[lang] ?: t.getValue("en")
    fun hp(lang: String) = row(lang)[0]
    fun xp(lang: String) = row(lang)[1]
    fun level(lang: String) = row(lang)[2]
    fun wave(lang: String) = row(lang)[3]
    fun choose(lang: String) = row(lang)[4]

    /** Result-screen labels (i18n statKills, statWaves, statLvl, statShardsRun, statTotalShards). */
    private val go = mapOf(
        "ar" to arrayOf("القتلات", "الموجات", "المستوى", "هذه الجولة", "إجمالي الشظايا"),
        "en" to arrayOf("Kills", "Waves", "Level", "This Run", "Total Shards"),
        "de" to arrayOf("Kills", "Wellen", "Level", "Dieser Run", "Splitter gesamt"),
        "id" to arrayOf("Kill", "Gelombang", "Level", "Run Ini", "Total Pecahan"),
        "es" to arrayOf("Muertes", "Oleadas", "Nivel", "Esta Partida", "Fragmentos Totales"),
        "zh" to arrayOf("击杀", "波次", "等级", "本局", "总碎片"),
        "hi" to arrayOf("किल", "वेव", "लेवल", "इस रन में", "कुल शार्ड"),
        "tr" to arrayOf("Öldürme", "Dalga", "Seviye", "Bu Oyun", "Toplam Kristal"),
        "ja" to arrayOf("キル", "ウェーブ", "レベル", "今回", "総シャード"),
        "fr" to arrayOf("Kills", "Vagues", "Niveau", "Cette Partie", "Éclats Totaux"),
        "pt" to arrayOf("Abates", "Ondas", "Nível", "Esta Partida", "Fragmentos Totais"),
        "ru" to arrayOf("Убийства", "Волны", "Уровень", "Этот Забег", "Всего Осколков"),
    )
    fun kills(lang: String) = (go[lang] ?: go.getValue("en"))[0]
    fun waves(lang: String) = (go[lang] ?: go.getValue("en"))[1]
    fun lvl(lang: String) = (go[lang] ?: go.getValue("en"))[2]
    fun run(lang: String) = (go[lang] ?: go.getValue("en"))[3]
    fun totalShards(lang: String) = (go[lang] ?: go.getValue("en"))[4]

    /** Shop toasts (i18n meta_notEnough, relic_no_slots). */
    private val shop = mapOf(
        "ar" to arrayOf("شظايا غير كافية", "لا توجد خانة فارغة"),
        "en" to arrayOf("Not enough", "No free slots"),
        "de" to arrayOf("Nicht genug", "Keine freien Slots"),
        "id" to arrayOf("Tidak cukup", "Tidak ada slot kosong"),
        "es" to arrayOf("Insuficiente", "Sin ranuras libres"),
        "zh" to arrayOf("碎片不足", "没有空槽位"),
        "hi" to arrayOf("काफ़ी नहीं", "कोई खाली स्लॉट नहीं"),
        "tr" to arrayOf("Yetersiz", "Boş yuva yok"),
        "ja" to arrayOf("シャード不足", "空きスロットなし"),
        "fr" to arrayOf("Insuffisant", "Pas d\'emplacement libre"),
        "pt" to arrayOf("Insuficiente", "Sem slots livres"),
        "ru" to arrayOf("Недостаточно", "Нет свободных слотов"),
    )
    fun notEnough(lang: String) = (shop[lang] ?: shop.getValue("en"))[0]
    fun noSlots(lang: String) = (shop[lang] ?: shop.getValue("en"))[1]
}
