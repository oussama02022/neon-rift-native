package com.oussama.neonrift

// Generated from systems/extras.js TXT; index = ExtraEventId (Game.h).
object ExtraStrings {
    private val data: Map<String, List<String>> = mapOf(
        "ar" to listOf("⚡ فيضان الأسراب!", "✦ اندفاع الذهب — نقاط ×2", "📦 إمدادات! التقط التعزيزات", "⚠ كمين! أحاطوا بك", "☄ وابل نيازك — ابتعد عن الدوائر الحمراء!", "☠ مطاردة الجبابرة — اهزمهم لتحصل على تعزيز", "✦ عدو ذهبي ظهر! اقتله قبل أن يهرب", "غنيمة ذهبية"),
        "en" to listOf("⚡ SWARM FRENZY!", "✦ GOLD RUSH — double score", "📦 SUPPLY DROP! Grab the power-ups", "⚠ AMBUSH! You are surrounded", "☄ METEOR SHOWER — avoid the red circles!", "☠ TITAN HUNT — defeat them for a power-up", "✦ GOLDEN ENEMY! Kill it before it escapes", "GOLDEN LOOT"),
        "hi" to listOf("⚡ झुंड का उन्माद!", "✦ गोल्ड रश — दोगुना स्कोर", "📦 सप्लाई ड्रॉप! पावर-अप उठाएँ", "⚠ घात! आप घिर गए हैं", "☄ उल्का वर्षा — लाल घेरों से बचें!", "☠ टाइटन शिकार — पावर-अप पाने के लिए उन्हें हराएँ", "✦ GOLDEN ENEMY! Kill it before it escapes", "GOLDEN LOOT"),
        "tr" to listOf("⚡ SÜRÜ ÇILGINLIĞI!", "✦ ALTIN HÜMMASI — çift skor", "📦 İKMAL PAKETİ! Güçlendirmeleri topla", "⚠ PUSU! Etrafın sarıldı", "☄ METEOR YAĞMURU — kırmızı dairelerden kaçın!", "☠ TİTAN AVI — güçlendirme için onları yen", "✦ GOLDEN ENEMY! Kill it before it escapes", "GOLDEN LOOT"),
        "ja" to listOf("⚡ 大群襲来！", "✦ ゴールドラッシュ — スコア2倍", "📦 補給投下！パワーアップを取れ", "⚠ 待ち伏せ！包囲された", "☄ 隕石群 — 赤い円から離れろ！", "☠ 巨人狩り — 倒せばパワーアップ", "✦ GOLDEN ENEMY! Kill it before it escapes", "GOLDEN LOOT"),
        "fr" to listOf("⚡ DÉFERLANTE !", "✦ RUÉE VERS L’OR — score ×2", "📦 LARGAGE ! Ramassez les bonus", "⚠ EMBUSCADE ! Vous êtes encerclé", "☄ PLUIE DE MÉTÉORES — évitez les cercles rouges !", "☠ CHASSE AUX TITANS — vainquez-les pour un bonus", "✦ GOLDEN ENEMY! Kill it before it escapes", "GOLDEN LOOT"),
        "es" to listOf("⚡ ¡OLEADA FRENÉTICA!", "✦ FIEBRE DEL ORO — puntos ×2", "📦 ¡SUMINISTROS! Recoge los potenciadores", "⚠ ¡EMBOSCADA! Estás rodeado", "☄ LLUVIA DE METEORITOS — ¡evita los círculos rojos!", "☠ CAZA DE TITANES — vence para un potenciador", "✦ GOLDEN ENEMY! Kill it before it escapes", "GOLDEN LOOT"),
        "zh" to listOf("⚡ 虫群狂潮！", "✦ 黄金热潮 — 双倍得分", "📦 空投补给！拾取强化", "⚠ 伏击！你被包围了", "☄ 流星雨 — 远离红圈！", "☠ 巨人狩猎 — 击败可得强化", "✦ GOLDEN ENEMY! Kill it before it escapes", "GOLDEN LOOT"),
        "pt" to listOf("⚡ FRENESI DE ENXAMES!", "✦ CORRIDA DO OURO — pontos ×2", "📦 SUPRIMENTOS! Pegue os bônus", "⚠ EMBOSCADA! Você está cercado", "☄ CHUVA DE METEOROS — evite os círculos vermelhos!", "☠ CAÇA AOS TITÃS — derrote para ganhar um bônus", "✦ GOLDEN ENEMY! Kill it before it escapes", "GOLDEN LOOT"),
        "ru" to listOf("⚡ НАШЕСТВИЕ РОЯ!", "✦ ЗОЛОТАЯ ЛИХОРАДКА — очки ×2", "📦 СБРОС ПРИПАСОВ! Подбирайте усиления", "⚠ ЗАСАДА! Вы окружены", "☄ МЕТЕОРИТНЫЙ ДОЖДЬ — держитесь вдали от красных кругов!", "☠ ОХОТА НА ТИТАНОВ — победите ради усиления", "✦ GOLDEN ENEMY! Kill it before it escapes", "GOLDEN LOOT"),
        "de" to listOf("⚡ SCHWARM-RAUSCH!", "✦ GOLDRAUSCH — doppelte Punkte", "📦 NACHSCHUB! Schnapp dir die Power-ups", "⚠ HINTERHALT! Du bist umzingelt", "☄ METEORSCHAUER — meide die roten Kreise!", "☠ TITANENJAGD — besiege sie für ein Power-up", "✦ GOLDEN ENEMY! Kill it before it escapes", "GOLDEN LOOT"),
        "id" to listOf("⚡ AMUKAN GEROMBOLAN!", "✦ GOLD RUSH — skor ganda", "📦 PASOKAN JATUH! Ambil power-up-nya", "⚠ PENYERGAPAN! Kamu terkepung", "☄ HUJAN METEOR — hindari lingkaran merah!", "☠ BURU TITAN — kalahkan untuk dapat power-up", "✦ GOLDEN ENEMY! Kill it before it escapes", "GOLDEN LOOT")
    )
    fun t(lang: String, id: Int): String = (data[lang] ?: data.getValue("en")).getOrElse(id) { "" }
}
