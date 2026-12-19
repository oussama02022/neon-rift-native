package com.oussama.neonrift

/** Named synergy combos (docs/SYNERGY_PLAN.md §6): names and one-line descriptions in the 12 languages; order = SynCombo in Data.h. */
object SynergyStrings {
    const val COUNT = 7
    private val NAMES = mapOf(
        "ar" to listOf("التجميد العميق", "شبكة العاصفة", "وابل المدفعية", "نار العنقاء", "بنك الدم", "أفق الحدث", "سلسلة القنّاص"),
        "en" to listOf("Deep Freeze", "Storm Network", "Artillery Barrage", "Phoenix Fire", "Blood Bank", "Event Horizon", "Marksman's Chain"),
        "es" to listOf("Congelación profunda", "Red de tormenta", "Descarga de artillería", "Fuego del fénix", "Banco de sangre", "Horizonte de sucesos", "Cadena del tirador"),
        "zh" to listOf("深度冰冻", "风暴网络", "炮兵弹幕", "凤凰之火", "血库", "事件视界", "神射链"),
        "ja" to listOf("ディープフリーズ", "ストームネットワーク", "砲撃の嵐", "フェニックスファイア", "ブラッドバンク", "イベントホライズン", "狙撃手の連鎖"),
        "fr" to listOf("Gel profond", "Réseau d'orage", "Barrage d'artillerie", "Feu du phénix", "Banque de sang", "Horizon des événements", "Chaîne du tireur"),
        "pt" to listOf("Congelamento profundo", "Rede de tempestade", "Barragem de artilharia", "Fogo da fênix", "Banco de sangue", "Horizonte de eventos", "Corrente do atirador"),
        "ru" to listOf("Глубокая заморозка", "Грозовая сеть", "Артобстрел", "Огонь феникса", "Банк крови", "Горизонт событий", "Цепь стрелка"),
        "de" to listOf("Tiefenfrost", "Sturmnetz", "Artillerie-Sperrfeuer", "Phönixfeuer", "Blutbank", "Ereignishorizont", "Scharfschützenkette"),
        "id" to listOf("Pembekuan Dalam", "Jaringan Badai", "Tembakan Artileri", "Api Phoenix", "Bank Darah", "Cakrawala Peristiwa", "Rantai Penembak Jitu"),
        "hi" to listOf("गहरा हिमीकरण", "तूफ़ान नेटवर्क", "तोपखाने की बौछार", "फ़ीनिक्स अग्नि", "रक्त बैंक", "इवेंट होराइज़न", "निशानेबाज़ की कड़ी"),
        "tr" to listOf("Derin Dondurma", "Fırtına Ağı", "Topçu Yağmuru", "Anka Ateşi", "Kan Bankası", "Olay Ufku", "Keskin Nişancı Zinciri"),
    )
    private val DESCS = mapOf(
        "ar" to listOf(
            "الأعداء المتجمدون يتحطمون بانفجار أوسع وأقوى.",
            "الصواعق على المتجمدين أو المبطّأين تقفز إلى 4 أهداف وأبعد.",
            "كل إصابة انفجارية خامسة تستدعي قذيفة هاون مجانية.",
            "إصابات النار تشفيك قليلاً.",
            "كل إصابة رابعة تشفيك إضافياً.",
            "إصابات الجاذبية تسحق كل عدو قريب.",
            "الضربة الحرجة تعلّم العدو: +20% ضرر عليه 4 ث."),
        "en" to listOf(
            "Frozen enemies shatter in a wider, stronger burst.",
            "Arcs on slowed or frozen enemies jump to 4 targets, farther.",
            "Every 5th explosive hit calls a free mortar blast.",
            "Fire hits mend you a little.",
            "Every 4th hit heals you extra.",
            "Gravity hits crush every enemy nearby.",
            "Crits mark an enemy: +20% damage for 4 s."),
        "es" to listOf(
            "Los enemigos congelados estallan con más fuerza y alcance.",
            "Los arcos sobre enemigos lentos o congelados saltan a 4 objetivos, más lejos.",
            "Cada 5.º impacto explosivo lanza un mortero gratis.",
            "Los impactos de fuego te curan un poco.",
            "Cada 4.º impacto te cura extra.",
            "Los impactos de gravedad aplastan a los enemigos cercanos.",
            "Los críticos marcan al enemigo: +20 % de daño durante 4 s."),
        "zh" to listOf(
            "冰冻的敌人会以更大更强的冲击碎裂。",
            "对减速或冰冻敌人的电弧可跳至4个目标，距离更远。",
            "每第5次爆炸命中会免费召唤一发迫击炮。",
            "火焰命中会少量治疗你。",
            "每第4次命中额外治疗你。",
            "引力命中会碾压附近所有敌人。",
            "暴击标记敌人：4秒内受到的伤害+20%。"),
        "ja" to listOf(
            "凍った敵がより広く強く砕け散る。",
            "減速・凍結した敵への放電が4体へ、より遠くまで飛ぶ。",
            "爆発ヒット5回ごとに迫撃砲を無料で発射。",
            "炎ヒットで少し回復する。",
            "4回ヒットごとに追加で回復する。",
            "重力ヒットが周囲の敵を押し潰す。",
            "クリティカルで敵にマーク：4秒間ダメージ+20%。"),
        "fr" to listOf(
            "Les ennemis gelés éclatent plus fort et plus large.",
            "Les arcs sur ennemis ralentis ou gelés sautent sur 4 cibles, plus loin.",
            "Un impact explosif sur 5 déclenche un mortier gratuit.",
            "Les coups de feu vous soignent un peu.",
            "Un coup sur 4 vous soigne en plus.",
            "Les coups de gravité écrasent tous les ennemis proches.",
            "Les critiques marquent l'ennemi : +20 % de dégâts pendant 4 s."),
        "pt" to listOf(
            "Inimigos congelados estilhaçam com mais força e alcance.",
            "Arcos em inimigos lentos ou congelados saltam para 4 alvos, mais longe.",
            "A cada 5.º impacto explosivo cai um morteiro grátis.",
            "Impactos de fogo curam você um pouco.",
            "A cada 4.º impacto você cura extra.",
            "Impactos de gravidade esmagam os inimigos próximos.",
            "Críticos marcam o inimigo: +20% de dano por 4 s."),
        "ru" to listOf(
            "Замороженные враги разлетаются сильнее и шире.",
            "Дуги по замедленным или замороженным врагам прыгают на 4 цели и дальше.",
            "Каждое 5-е взрывное попадание вызывает бесплатный миномётный удар.",
            "Огненные попадания немного лечат вас.",
            "Каждое 4-е попадание лечит дополнительно.",
            "Попадания гравитации давят всех врагов рядом.",
            "Криты отмечают врага: +20% урона в течение 4 с."),
        "de" to listOf(
            "Gefrorene Gegner zerspringen mit größerer, stärkerer Wucht.",
            "Blitze auf verlangsamte oder gefrorene Gegner springen auf 4 Ziele, weiter.",
            "Jeder 5. Explosivtreffer ruft einen Gratis-Mörserschlag.",
            "Feuertreffer heilen dich ein wenig.",
            "Jeder 4. Treffer heilt zusätzlich.",
            "Gravitationstreffer zerquetschen alle Gegner in der Nähe.",
            "Krits markieren den Gegner: +20 % Schaden für 4 s."),
        "id" to listOf(
            "Musuh beku pecah dengan ledakan lebih luas dan kuat.",
            "Busur pada musuh lambat atau beku melompat ke 4 target, lebih jauh.",
            "Setiap tembakan peledak ke-5 memanggil mortir gratis.",
            "Tembakan api menyembuhkanmu sedikit.",
            "Setiap tembakan ke-4 menyembuhkan ekstra.",
            "Tembakan gravitasi menghancurkan semua musuh di dekat.",
            "Kritis menandai musuh: +20% damage selama 4 dtk."),
        "hi" to listOf(
            "जमे हुए दुश्मन ज़्यादा बड़े और तेज़ धमाके से टूटते हैं।",
            "धीमे या जमे दुश्मनों पर बिजली 4 लक्ष्यों तक, और दूर तक जाती है।",
            "हर 5वें विस्फोटक वार पर मुफ़्त मोर्टार गिरता है।",
            "आग के वार आपको थोड़ा ठीक करते हैं।",
            "हर 4वें वार पर अतिरिक्त इलाज मिलता है।",
            "गुरुत्व के वार आसपास के हर दुश्मन को कुचलते हैं।",
            "क्रिट दुश्मन को चिह्नित करता है: 4 सेकंड +20% नुकसान।"),
        "tr" to listOf(
            "Donmuş düşmanlar daha geniş ve güçlü patlamayla parçalanır.",
            "Yavaş veya donmuş düşmanlardaki yaylar 4 hedefe, daha uzağa atlar.",
            "Her 5. patlayıcı isabet bedava havan atışı çağırır.",
            "Ateş isabetleri seni biraz iyileştirir.",
            "Her 4. isabet ekstra iyileştirir.",
            "Yerçekimi isabetleri yakındaki tüm düşmanları ezer.",
            "Kritikler düşmanı işaretler: 4 sn boyunca +%20 hasar."),
    )
    private val TITLE = mapOf(
        "ar" to "التآزرات",
        "en" to "Synergies",
        "es" to "Sinergias",
        "zh" to "协同效果",
        "ja" to "シナジー",
        "fr" to "Synergies",
        "pt" to "Sinergias",
        "ru" to "Синергии",
        "de" to "Synergien",
        "id" to "Sinergi",
        "hi" to "तालमेल",
        "tr" to "Sinerjiler",
    )
    fun title(lang: String) = TITLE[lang] ?: TITLE["en"]!!
    fun name(lang: String, i: Int) = (NAMES[lang] ?: NAMES["en"]!!).getOrElse(i) { "" }
    fun desc(lang: String, i: Int) = (DESCS[lang] ?: DESCS["en"]!!).getOrElse(i) { "" }
}
