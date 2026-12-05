package com.oussama.neonrift

// Generated from systems/expansion.js boss ranking and the original i18n (chapter boss names).
object BossRanks {
    /** index = BOSSES index (InfoData boss_<i>) */
    val endless = listOf("[D #20]", "[D #19]", "[D #18]", "[D #17]", "[D #16]", "[C #15]", "[C #14]", "[C #13]", "[C #12]", "[C #11]", "[B #9]", "[B #10]", "[B #7]", "[B #8]", "[A #6]", "[A #5]", "[A #4]", "[S #3]", "[S #2]", "[SS #1]")
    /** index = STORY_BOSSES index */
    val story = listOf("[D #20]", "[D #19]", "[D #18]", "[D #17]", "[D #16]", "[C #15]", "[C #14]", "[C #13]", "[C #12]", "[C #11]", "[B #10]", "[B #9]", "[B #8]", "[B #7]", "[A #6]", "[A #5]", "[A #4]", "[S #3]", "[S #2]", "[SS #1]")
    private val storyNames: Map<String, List<String>> = mapOf(
        "ar" to listOf("الحارس الأول", "ملك الرمال", "سيد الغابة", "التنين الجليدي", "وحش السموم", "العملاق الكريستالي", "شبح المدينة", "سيد البركان", "حارس الأطلال", "عملاق الأرض", "ملك الظلال", "سيد الهاوية", "سيد النجوم", "سيد النيون", "سيد الأشباح", "عابر الأبعاد", "العميل", "سيد الشياطين", "حدود الفراغ", "قلب الصدع"),
        "en" to listOf("The First Guardian", "Sand King", "Forest Lord", "Ice Dragon", "Toxin Beast", "Crystal Giant", "City Ghost", "Volcano Lord", "Ruin Guardian", "Earth Colossus", "Shadow King", "Abyss Lord", "Star Sovereign", "Neon Lord", "Ghost Master", "Dimension Walker", "The Agent", "Demon Lord", "Void Boundary", "Heart of the Rift"),
        "es" to listOf("El Primer Guardián", "Rey de Arena", "Señor del Bosque", "Dragón de Hielo", "Bestia Tóxica", "Gigante de Cristal", "Fantasma Urbano", "Señor Volcán", "Guardián de Ruinas", "Coloso de Tierra", "Rey de Sombras", "Señor del Abismo", "Soberano Estelar", "Señor Neón", "Maestro Fantasma", "Caminante Dimensional", "El Agente", "Señor Demonio", "Frontera del Vacío", "Corazón del Rift"),
        "zh" to listOf("首位守护者", "沙王", "森林之王", "冰霜巨龙", "毒素巨兽", "水晶巨人", "城市幽灵", "火山之主", "废墟守护者", "大地巨像", "暗影之王", "深渊之主", "星辰之主", "霓虹之主", "幽灵大师", "次元行者", "特工", "恶魔之王", "虚空边界", "裂隙之心"),
        "ja" to listOf("最初の守護者", "砂の王", "森の主", "氷の竜", "毒の獣", "水晶の巨人", "都市の幽霊", "火山の主", "廃墟の守護者", "大地の巨像", "影の王", "深淵の主", "星の君主", "ネオンの主", "幽霊使い", "次元の行者", "エージェント", "悪魔の主", "虚無の境界", "リフトの心臓"),
        "fr" to listOf("Le Premier Gardien", "Roi du Sable", "Seigneur de la Forêt", "Dragon de Glace", "Bête Toxique", "Géant de Cristal", "Fantôme Urbain", "Seigneur Volcan", "Gardien des Ruines", "Colosse de Terre", "Roi des Ombres", "Seigneur de l'Abîme", "Souverain Stellaire", "Seigneur Néon", "Maître Fantôme", "Marcheur Dimensionnel", "L'Agent", "Seigneur Démon", "Frontière du Vide", "Cœur du Rift"),
        "pt" to listOf("O Primeiro Guardião", "Rei da Areia", "Senhor da Floresta", "Dragão de Gelo", "Besta Tóxica", "Gigante de Cristal", "Fantasma Urbano", "Senhor do Vulcão", "Guardião das Ruínas", "Colosso de Terra", "Rei das Sombras", "Senhor do Abismo", "Soberano Estelar", "Senhor Neon", "Mestre Fantasma", "Andarilho Dimensional", "O Agente", "Senhor Demônio", "Fronteira do Vazio", "Coração do Rift"),
        "ru" to listOf("Первый Страж", "Король Песков", "Владыка Леса", "Ледяной Дракон", "Токсичный Зверь", "Кристальный Гигант", "Городской Призрак", "Владыка Вулкана", "Страж Руин", "Колосс Земли", "Король Теней", "Владыка Бездны", "Звёздный Государь", "Владыка Неона", "Мастер Призраков", "Странник Измерений", "Агент", "Владыка Демонов", "Граница Пустоты", "Сердце Разлома"),
        "de" to listOf("Der erste Wächter", "Sandkönig", "Waldfürst", "Eisdrache", "Giftbestie", "Kristallriese", "Stadtgeist", "Vulkanfürst", "Ruinenwächter", "Erdkoloss", "Schattenkönig", "Abgrundfürst", "Sternenherrscher", "Neonfürst", "Geistermeister", "Dimensionswanderer", "Der Agent", "Dämonenfürst", "Void-Grenze", "Herz des Risses"),
        "id" to listOf("Penjaga Pertama", "Raja Pasir", "Penguasa Hutan", "Naga Es", "Monster Toksin", "Raksasa Kristal", "Hantu Kota", "Penguasa Vulkano", "Penjaga Reruntuhan", "Kolosus Bumi", "Raja Bayangan", "Penguasa Jurang", "Penguasa Bintang", "Penguasa Neon", "Tuan Hantu", "Penjelajah Dimensi", "Sang Agen", "Raja Iblis", "Batas Void", "Jantung Rift"),
        "hi" to listOf("पहला रक्षक", "रेत का राजा", "वन स्वामी", "आइस ड्रैगन", "टॉक्सिन बीस्ट", "क्रिस्टल दानव", "शहर का भूत", "ज्वालामुखी स्वामी", "खंडहर रक्षक", "पृथ्वी महाकाय", "छाया राजा", "खाई स्वामी", "तारा सम्राट", "नियॉन लॉर्ड", "घोस्ट मास्टर", "आयाम यात्री", "द एजेंट", "दानव राज", "वॉइड सीमा", "रिफ्ट का हृदय"),
        "tr" to listOf("İlk Muhafız", "Kum Kralı", "Orman Efendisi", "Buz Ejderi", "Zehir Canavarı", "Kristal Dev", "Şehir Hayaleti", "Yanardağ Efendisi", "Harabe Muhafızı", "Dünya Devi", "Gölge Kral", "Uçurum Efendisi", "Yıldız Hükümdarı", "Neon Efendisi", "Hayalet Üstadı", "Boyut Yürüyen", "Ajan", "Şeytan Efendisi", "Boşluk Sınırı", "Yarığın Kalbi")
    )

    /** [code] = NativeGameView.boss()[4]: endless index, or -1 - chapter boss index. */
    fun name(lang: String, code: Int): String? {
        if (code < 0) {
            val i = -1 - code
            val n = (storyNames[lang] ?: storyNames["en"])?.getOrNull(i) ?: return null
            return n + " " + story.getOrElse(i) { "" }
        }
        val e = InfoData.bosses.firstOrNull { it.id == "boss_$code" } ?: return null
        return (e.names[lang] ?: e.names["en"] ?: return null) + " " + endless.getOrElse(code) { "" }
    }
}
