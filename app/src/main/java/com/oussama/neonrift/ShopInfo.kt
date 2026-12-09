package com.oussama.neonrift

// Owner item 77: text for the shop "!" info popups. Skin abilities are the NEW ones of this port
// (not the original game's); relics/companions reuse their existing *_desc strings.
object ShopInfo {
    private val skinAr = mapOf(
        "default" to listOf("بلا قدرة خاصة.", "السفينة الأساسية المتوازنة."),
        "crimson" to listOf("عطش الدم: كل عدو تقتله يعيد لك 5 صحة (1 للنخبة).", "رصاصها أحمر."),
        "frost" to listOf("صقيع: 9% فرصة لتجميد العدو الذي تصيبه 1.2 ثانية.", "لا يتجمد العدو نفسه مجدداً قبل 3 ثوانٍ، والزعماء يُبطَّأون فقط."),
        "emerald" to listOf("سمّ: 15% فرصة لتسميم العدو 3.5 ثانية.", "درع: كل 18 ثانية يمتص ضربة واحدة ويعالجك قليلاً."),
        "golden" to listOf("تحويل ذهبي: 4% فرصة لتحويل عدو عادي إلى عدو ذهبي يقاتل بجانب الأعداء ولا يهرب. عند موته يعطي غنيمة ذهبية (حد أقصى عدوّان).", "لمسة ميداس: +25% شظايا بعد كل جولة."),
        "void" to listOf("ثقب أسود: كل 13 ثانية يظهر ثقب أسود صغير على أقرب عدو يسحب الأعداء ويؤذيهم 3 ثوانٍ."),
        "inferno" to listOf("حرق: 15% فرصة لإشعال العدو 3 ثوانٍ فيتلقى ضرراً مستمراً."),
        "spectral" to listOf("استمالة: 7% فرصة عندما يطلق عدو النار عليك أن ينقلب حليفاً بذيل أخضر 20 ثانية، يقاتل الأعداء وهم يهاجمونه (حد أقصى حليفان، لا يشمل الزعماء).", "انزياح طيفي: عند ضربة قاتلة تصبح غير قابل للإصابة 1.5 ثانية مع دفعة سرعة (كل 10 ثوانٍ).")
    )
    private val skinEn = mapOf(
        "default" to listOf("No special ability.", "The balanced starter ship."),
        "crimson" to listOf("Bloodthirst: each kill restores 5 HP (1 for elites).", "Red bullets."),
        "frost" to listOf("Frost: 9% chance to freeze the enemy you hit for 1.2 s.", "The same enemy can't be refrozen for 3 s; bosses are only slowed."),
        "emerald" to listOf("Poison: 15% chance to poison the enemy for 3.5 s.", "Shield: every 18 s it absorbs one hit and heals a little."),
        "golden" to listOf("Gold conversion: 4% chance to turn a normal enemy into a gold fighter that fights on and never flees. It drops golden loot when it dies (max 2 at a time).", "Midas touch: +25% shards after every run."),
        "void" to listOf("Black hole: every 13 s a small black hole appears on the nearest enemy, pulling and damaging enemies for 3 s."),
        "inferno" to listOf("Burn: 15% chance to ignite the enemy for 3 s, dealing damage over time."),
        "spectral" to listOf("Charm: 7% chance when an enemy shoots at you that it turns into an ally with a green trail for 20 s; it fights enemies and they attack it (max 2 allies, bosses immune).", "Phase shift: on a lethal hit you become untouchable for 1.5 s with a speed boost (every 10 s).")
    )
    fun skin(lang: String, id: String): List<String> = (if (lang == "ar") skinAr else skinEn)[id] ?: emptyList()

    fun title(lang: String) = if (lang == "ar") "قدرات جديدة" else "New abilities"
    fun closeLabel(lang: String) = if (lang == "ar") "إغلاق" else "Close"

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
