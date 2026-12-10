package com.oussama.neonrift

// Owner item 77: text for the shop "!" info popups. Skin abilities are the NEW ones of this port
// (not the original game's); relics/companions reuse their existing *_desc strings.
// All 12 languages of the game. Order of every list in T:
//   0 none (default/crimson) | 1 frost: freeze | 2 frost: refreeze/bosses | 3 emerald: poison | 4 golden: gold conversion
//   5 void: black hole | 6 crimson: burn | 7 spectral: charm   (inferno: meteor, see `meteor` below)
object ShopInfo {
    private val T: Map<String, List<String>> = mapOf(
        "ar" to listOf(
            "بلا قدرة خاصة.",
            "تجميد: 9% فرصة لتجميد العدو الذي تصيبه 1.2 ثانية.",
            "لا يُجمَّد العدو نفسه مجدداً قبل 3 ثوانٍ، والزعماء يُبطَّأون فقط.",
            "سمّ: 15% فرصة لتسميم العدو الذي تصيبه 3.5 ثانية.",
            "تحويل ذهبي: 4% فرصة لتحويل عدو عادي إلى عدو ذهبي يقاتل ولا يهرب، وعند موته يعطي غنيمة العدو الذهبي (حد أقصى عدوّان).",
            "ثقب أسود: كل 13 ثانية يظهر ثقب أسود صغير يسحب الأعداء ويؤذيهم 3 ثوانٍ.",
            "حرق: 15% فرصة لإشعال العدو الذي تصيبه 3 ثوانٍ.",
            "استمالة: 7% فرصة عندما يطلق عدو النار عليك أن ينقلب حليفاً بذيل أخضر 20 ثانية، يقاتل الأعداء وهم يهاجمونه (حد أقصى حليفان، لا يشمل الزعماء)."
        ),
        "en" to listOf(
            "No special ability.",
            "Freeze: 9% chance to freeze the enemy you hit for 1.2 s.",
            "The same enemy can't be refrozen for 3 s; bosses are only slowed.",
            "Poison: 15% chance to poison the enemy you hit for 3.5 s.",
            "Gold conversion: 4% chance to turn a normal enemy into a gold fighter that fights on and never flees; it drops the gold enemy loot when it dies (max 2 at a time).",
            "Black hole: every 13 s a small black hole appears, pulling and damaging enemies for 3 s.",
            "Burn: 15% chance to ignite the enemy you hit for 3 s.",
            "Charm: 7% chance when an enemy shoots at you that it turns into an ally with a green trail for 20 s; it fights enemies and they attack it (max 2 allies, bosses immune)."
        ),
        "de" to listOf(
            "Keine Spezialfähigkeit.",
            "Einfrieren: 9 % Chance, den getroffenen Gegner 1,2 s lang einzufrieren.",
            "Derselbe Gegner kann 3 s lang nicht erneut eingefroren werden; Bosse werden nur verlangsamt.",
            "Gift: 15 % Chance, den getroffenen Gegner 3,5 s lang zu vergiften.",
            "Goldumwandlung: 4 % Chance, einen normalen Gegner in einen goldenen Kämpfer zu verwandeln, der weiterkämpft und nie flieht; beim Tod lässt er die Beute des goldenen Gegners fallen (max. 2 gleichzeitig).",
            "Schwarzes Loch: Alle 13 s erscheint ein kleines schwarzes Loch, das Gegner 3 s lang anzieht und beschädigt.",
            "Brand: 15 % Chance, den getroffenen Gegner 3 s lang zu entzünden.",
            "Bezauberung: 7 % Chance, dass ein Gegner, der auf dich schießt, 20 s lang zu einem Verbündeten mit grünem Schweif wird; er bekämpft Gegner und wird von ihnen angegriffen (max. 2 Verbündete, Bosse immun)."
        ),
        "id" to listOf(
            "Tanpa kemampuan khusus.",
            "Beku: peluang 9% membekukan musuh yang kamu tembak selama 1,2 dtk.",
            "Musuh yang sama tidak bisa dibekukan lagi selama 3 dtk; bos hanya diperlambat.",
            "Racun: peluang 15% meracuni musuh yang kamu tembak selama 3,5 dtk.",
            "Konversi emas: peluang 4% mengubah musuh biasa menjadi petarung emas yang terus bertarung dan tidak pernah kabur; saat mati ia menjatuhkan jarahan musuh emas (maks. 2 sekaligus).",
            "Lubang hitam: setiap 13 dtk muncul lubang hitam kecil yang menarik dan melukai musuh selama 3 dtk.",
            "Bakar: peluang 15% membakar musuh yang kamu tembak selama 3 dtk.",
            "Pesona: peluang 7% saat musuh menembakmu, musuh itu berubah menjadi sekutu berekor hijau selama 20 dtk; ia melawan musuh dan mereka menyerangnya (maks. 2 sekutu, bos kebal)."
        ),
        "es" to listOf(
            "Sin habilidad especial.",
            "Congelar: 9 % de probabilidad de congelar al enemigo que impactes durante 1,2 s.",
            "El mismo enemigo no puede volver a congelarse durante 3 s; los jefes solo se ralentizan.",
            "Veneno: 15 % de probabilidad de envenenar al enemigo que impactes durante 3,5 s.",
            "Conversión dorada: 4 % de probabilidad de convertir a un enemigo normal en un luchador dorado que sigue peleando y nunca huye; al morir suelta el botín del enemigo dorado (máx. 2 a la vez).",
            "Agujero negro: cada 13 s aparece un pequeño agujero negro que atrae y daña a los enemigos durante 3 s.",
            "Quemadura: 15 % de probabilidad de prender fuego al enemigo que impactes durante 3 s.",
            "Hechizo: 7 % de probabilidad, cuando un enemigo te dispara, de convertirlo en aliado con estela verde durante 20 s; lucha contra los enemigos y estos lo atacan (máx. 2 aliados, jefes inmunes)."
        ),
        "zh" to listOf(
            "无特殊能力。",
            "冰冻：命中的敌人有 9% 几率被冰冻 1.2 秒。",
            "同一敌人 3 秒内不会再次被冰冻；首领只会被减速。",
            "中毒：命中的敌人有 15% 几率中毒 3.5 秒。",
            "黄金转化：有 4% 几率把普通敌人变成会继续战斗、从不逃跑的黄金战士；它死亡时掉落黄金敌人的战利品（同时最多 2 个）。",
            "黑洞：每 13 秒出现一个小黑洞，吸引并伤害敌人，持续 3 秒。",
            "燃烧：命中的敌人有 15% 几率被点燃 3 秒。",
            "魅惑：敌人向你开火时有 7% 几率变成带绿色拖尾的盟友，持续 20 秒；它会与敌人作战，敌人也会攻击它（最多 2 个盟友，首领免疫）。"
        ),
        "hi" to listOf(
            "कोई विशेष क्षमता नहीं।",
            "फ्रीज़: जिस दुश्मन को आप मारते हैं उसे 1.2 सेकंड के लिए जमाने की 9% संभावना।",
            "वही दुश्मन 3 सेकंड तक दोबारा नहीं जम सकता; बॉस केवल धीमे होते हैं।",
            "ज़हर: जिस दुश्मन को आप मारते हैं उसे 3.5 सेकंड के लिए ज़हर देने की 15% संभावना।",
            "सोने में बदलना: किसी सामान्य दुश्मन को सुनहरे योद्धा में बदलने की 4% संभावना, जो लड़ता रहता है और कभी भागता नहीं; मरने पर वह सुनहरे दुश्मन का इनाम गिराता है (एक समय में अधिकतम 2)।",
            "ब्लैक होल: हर 13 सेकंड में एक छोटा ब्लैक होल दिखता है जो 3 सेकंड तक दुश्मनों को खींचता और नुकसान पहुँचाता है।",
            "जलना: जिस दुश्मन को आप मारते हैं उसे 3 सेकंड के लिए जलाने की 15% संभावना।",
            "वशीकरण: जब कोई दुश्मन आप पर गोली चलाता है तो 7% संभावना है कि वह 20 सेकंड के लिए हरी पूँछ वाला सहयोगी बन जाए; वह दुश्मनों से लड़ता है और वे उस पर हमला करते हैं (अधिकतम 2 सहयोगी, बॉस प्रतिरोधी)।"
        ),
        "tr" to listOf(
            "Özel yetenek yok.",
            "Dondurma: Vurduğun düşmanı 1,2 sn dondurma şansı %9.",
            "Aynı düşman 3 sn boyunca tekrar dondurulamaz; patronlar yalnızca yavaşlatılır.",
            "Zehir: Vurduğun düşmanı 3,5 sn zehirleme şansı %15.",
            "Altın dönüşümü: Normal bir düşmanı savaşmaya devam eden ve asla kaçmayan altın bir savaşçıya dönüştürme şansı %4; öldüğünde altın düşmanın ganimetini bırakır (aynı anda en fazla 2).",
            "Kara delik: Her 13 sn'de küçük bir kara delik belirir; düşmanları 3 sn boyunca çeker ve hasar verir.",
            "Yanma: Vurduğun düşmanı 3 sn yakma şansı %15.",
            "Büyüleme: Bir düşman sana ateş ettiğinde %7 şansla 20 sn boyunca yeşil izli bir müttefike dönüşür; düşmanlarla savaşır ve onlar ona saldırır (en fazla 2 müttefik, patronlar bağışık)."
        ),
        "ja" to listOf(
            "特殊能力なし。",
            "凍結：命中した敵を9%の確率で1.2秒間凍らせる。",
            "同じ敵は3秒間再凍結されない。ボスは減速のみ。",
            "毒：命中した敵を15%の確率で3.5秒間毒状態にする。",
            "黄金化：4%の確率で通常の敵を、戦い続けて決して逃げない黄金の戦士に変える。倒すと黄金の敵の戦利品を落とす（同時に最大2体）。",
            "ブラックホール：13秒ごとに小さなブラックホールが現れ、3秒間敵を引き寄せてダメージを与える。",
            "燃焼：命中した敵を15%の確率で3秒間燃やす。",
            "魅了：敵があなたを撃つとき7%の確率で、緑の尾を引く味方に20秒間変わる。敵と戦い、敵も味方を攻撃する（最大2体、ボスは無効）。"
        ),
        "fr" to listOf(
            "Aucune capacité spéciale.",
            "Gel : 9 % de chances de geler l'ennemi touché pendant 1,2 s.",
            "Le même ennemi ne peut pas être regelé pendant 3 s ; les boss sont seulement ralentis.",
            "Poison : 15 % de chances d'empoisonner l'ennemi touché pendant 3,5 s.",
            "Conversion en or : 4 % de chances de transformer un ennemi normal en combattant doré qui continue de se battre et ne fuit jamais ; à sa mort il lâche le butin de l'ennemi doré (max. 2 à la fois).",
            "Trou noir : toutes les 13 s, un petit trou noir apparaît, attire et blesse les ennemis pendant 3 s.",
            "Brûlure : 15 % de chances d'enflammer l'ennemi touché pendant 3 s.",
            "Charme : 7 % de chances, quand un ennemi vous tire dessus, qu'il devienne un allié à traînée verte pendant 20 s ; il combat les ennemis et ils l'attaquent (max. 2 alliés, boss immunisés)."
        ),
        "pt" to listOf(
            "Sem habilidade especial.",
            "Congelamento: 9% de chance de congelar o inimigo atingido por 1,2 s.",
            "O mesmo inimigo não pode ser congelado de novo por 3 s; chefes são apenas retardados.",
            "Veneno: 15% de chance de envenenar o inimigo atingido por 3,5 s.",
            "Conversão dourada: 4% de chance de transformar um inimigo comum em um lutador dourado que continua lutando e nunca foge; ao morrer, solta o saque do inimigo dourado (máx. 2 ao mesmo tempo).",
            "Buraco negro: a cada 13 s surge um pequeno buraco negro que atrai e fere os inimigos por 3 s.",
            "Queimadura: 15% de chance de incendiar o inimigo atingido por 3 s.",
            "Encanto: 7% de chance, quando um inimigo atira em você, de ele virar um aliado com rastro verde por 20 s; ele luta contra os inimigos e eles o atacam (máx. 2 aliados, chefes imunes)."
        ),
        "ru" to listOf(
            "Нет особой способности.",
            "Заморозка: 9% шанс заморозить пораженного врага на 1,2 с.",
            "Того же врага нельзя заморозить повторно в течение 3 с; боссов только замедляет.",
            "Яд: 15% шанс отравить пораженного врага на 3,5 с.",
            "Золотое превращение: 4% шанс превратить обычного врага в золотого бойца, который продолжает сражаться и никогда не бежит; после смерти он роняет добычу золотого врага (одновременно не более 2).",
            "Чёрная дыра: каждые 13 с появляется маленькая чёрная дыра, притягивающая и ранящая врагов в течение 3 с.",
            "Поджог: 15% шанс поджечь пораженного врага на 3 с.",
            "Очарование: 7% шанс, что враг, стреляющий в вас, станет союзником с зелёным следом на 20 с; он сражается с врагами, и они атакуют его (не более 2 союзников, боссы неуязвимы)."
        )
    )

    // inferno core: meteor strike on the enemy that was hit (8% per bullet hit)
    private val meteor = mapOf(
        "ar" to "نيزك: 8% فرصة عند إصابة عدو أن يسقط نيزك على موضعه ويؤذي الأعداء القريبين منه.",
        "en" to "Meteor: 8% chance when you hit an enemy to call a meteor down on it, damaging the enemies around.",
        "de" to "Meteor: 8% Chance, bei einem Treffer einen Meteor auf den Gegner herabzurufen, der Gegner in der Nähe verletzt.",
        "id" to "Meteor: 8% peluang saat mengenai musuh untuk menjatuhkan meteor ke arahnya dan melukai musuh di sekitarnya.",
        "es" to "Meteoro: 8% de probabilidad al golpear a un enemigo de hacer caer un meteoro sobre él, dañando a los enemigos cercanos.",
        "zh" to "陨石：击中敌人时有 8% 几率在其位置召下陨石，伤害周围敌人。",
        "hi" to "उल्का: दुश्मन को मारने पर 8% संभावना कि उस पर उल्का गिरे और आसपास के दुश्मनों को नुकसान पहुँचे।",
        "tr" to "Meteor: Bir düşmana vurduğunda %8 ihtimalle üzerine meteor düşürür ve çevresindeki düşmanlara zarar verir.",
        "ja" to "隕石：敵に命中すると 8% の確率でその位置に隕石を落とし、周囲の敵にダメージを与える。",
        "fr" to "Météore : 8 % de chances, en touchant un ennemi, de faire tomber un météore sur lui et de blesser les ennemis proches.",
        "pt" to "Meteoro: 8% de chance ao acertar um inimigo de derrubar um meteoro sobre ele, ferindo os inimigos próximos.",
        "ru" to "Метеор: 8% шанс при попадании по врагу обрушить на него метеор, ранящий врагов поблизости."
    )

    private val titles = mapOf(
        "ar" to "قدرات جديدة", "en" to "New abilities", "de" to "Neue Fähigkeiten", "id" to "Kemampuan baru",
        "es" to "Nuevas habilidades", "zh" to "新能力", "hi" to "नई क्षमताएँ", "tr" to "Yeni yetenekler",
        "ja" to "新しい能力", "fr" to "Nouvelles capacités", "pt" to "Novas habilidades", "ru" to "Новые способности"
    )
    // "close" words are the ones the original game uses (i18n_*.js `close`).
    private val closes = mapOf(
        "ar" to "إغلاق", "en" to "Close", "de" to "Schließen", "id" to "Tutup", "es" to "Cerrar", "zh" to "关闭",
        "hi" to "बंद करें", "tr" to "Kapat", "ja" to "閉じる", "fr" to "Fermer", "pt" to "Fechar", "ru" to "Закрыть"
    )

    fun skin(lang: String, id: String): List<String> {
        val t = T[lang] ?: T.getValue("en")
        return when (id) {
            "default" -> listOf(t[0])
            "crimson" -> listOf(t[6])
            "frost" -> listOf(t[1], t[2])
            "emerald" -> listOf(t[3])
            "golden" -> listOf(t[4])
            "void" -> listOf(t[5])
            "inferno" -> listOf(meteor[lang] ?: meteor.getValue("en"))
            "spectral" -> listOf(t[7])
            else -> emptyList()
        }
    }

    fun title(lang: String) = titles[lang] ?: titles.getValue("en")
    fun closeLabel(lang: String) = closes[lang] ?: closes.getValue("en")

    // Simple word wrap (works for RTL too, words are measured individually).
    fun wrap(p: android.graphics.Paint, text: String, maxW: Float): List<String> {
        val out = ArrayList<String>(); var cur = ""
        for (w in text.split(' ')) {
            val t = if (cur.isEmpty()) w else "$cur $w"
            if (p.measureText(t) > maxW && cur.isNotEmpty()) { out.add(cur); cur = w } else cur = t
        }
        if (cur.isNotEmpty()) out.add(cur)
        return out
    }
}
