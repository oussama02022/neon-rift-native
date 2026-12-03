package com.oussama.neonrift

/** Upgrade texts ported from js/systems/i18n_ar_en.js (ids follow native enum UpgradeId order). */
object UpgradeStrings {
    data class Info(val id: String, val icon: String, val name: String, val ar: String, val en: String, val max: Int)

    val list = listOf(
        Info("overclock", "⚡", "OVERDRIVE", "سرعة الإطلاق +15% (حد 0.12ث)", "Fire rate +15%", 6),
        Info("caliber", "💥", "PLASMA CORE", "الضرر +20% (حد 350%)", "Damage +20%", 9),
        Info("reactor", "💨", "REACTOR", "سرعة الحركة +15% (حد 300%)", "Move speed +15%", 11),
        Info("armor", "🛡️", "NANO ARMOR", "أقصى HP +10 (حد 300)", "Max HP +10", 18),
        Info("multishot", "🔱", "SPLIT SHOT", "+1 مقذوف (حد 4)", "+1 projectile (max 4)", 3),
        Info("magnet", "🧲", "VOID MAGNET", "مدى الالتقاط +50% (حد 1000%)", "Pickup range +50%", 18),
        Info("crit", "🎯", "CRIT MATRIX", "فرصة حرجة +7% (حد 70%)", "Crit chance +7%", 7),
        Info("critdmg", "💀", "DEADLY STRIKE", "ضرر حرج +0.5x (حد 5x)", "Crit damage +0.5x", 10),
        Info("giant", "⚫", "HEAVY ROUNDS", "حجم الرصاص +35% (3 مستويات)", "Bullet size +35%", 3),
        Info("duration", "⏳", "TIME BENDER", "مدة القدرات المؤقتة +10ث (حد 120ث)", "Temp powers +10s", 6),
        Info("pierce", "➡️", "RAILGUN", "مؤقت — الرصاص يخترق عدوًا إضافيًا", "Temp — pierce +1", 5),
        Info("lifesteal", "🩸", "VAMPIRIC CORE", "مؤقت — استعادة HP عند القتل", "Temp — heal on kill", 3),
        Info("explosive", "🔴", "PLASMA BURST", "مؤقت — انفجار عند الإصابة", "Temp — explode on hit", 5),
        Info("homing", "🎯", "SEEKER AI", "مؤقت — الرصاص يتبع الأعداء", "Temp — homing bullets", 5),
        Info("regen", "💚", "NANO REGEN", "مؤقت — استعادة HP تلقائيًا", "Temp — auto regen", 5),
        Info("xpboost", "📚", "DATA SIPHON", "مؤقت — XP مضاعف", "Temp — bonus XP", 5),
        Info("streak", "🔥", "KILL STREAK", "ضرر يتراكم مع القتل المتتالي (حتى 10 طبقات)", "Damage stacks with chained kills (up to 10)", 5),
        Info("brainchip", "🧠", "BRAIN CHIP", "الخبرة المكتسبة +8%", "XP gain +8%", 5),
        Info("plating", "🛡️", "PLATING", "تقليل الضرر المستلم 4% (حد 28%)", "Damage taken -4% (cap 28%)", 5),
        Info("adrenaline", "💉", "ADRENALINE", "إطلاق أسرع عند HP أقل من 40%", "Faster fire below 40% HP", 5),
        Info("surge", "✨", "LEVEL SURGE", "شفاء 10% من الصحة عند كل مستوى", "Heal 10% max HP on level-up", 5),
        Info("orbmagnet", "🌠", "ORB MAGNET", "مدى جذب الأوربات +25%", "Orb pickup range +25%", 5),
        Info("luck", "🍀", "LUCK", "فرصة أعلى لبطاقات نادرة", "Better chance of rare cards", 4),
        Info("blades", "⚔️", "ORBIT BLADES", "شفرات تدور حولك 40 ثانية (حتى 3)", "Spinning blades for 40s (up to 3)", 3),
        Info("nukedmg", "☢️", "NUKE POWER", "ضرر النووي +40 (من المستوى 10)", "Nuke damage +40 (from level 10)", 8),
        Info("nukeradius", "💥", "NUKE RANGE", "نصف قطر النووي أكبر", "Larger nuke radius", 6),
        Info("nukerate", "⚡", "NUKE CHARGER", "شحن النووي أسرع +25%", "Nuke charges 25% faster", 6),
        Info("nukecharges", "🔋", "NUKE CELLS", "شحنة نووي إضافية جاهزة", "One more stored nuke charge", 2),
        Info("thorns", "🌵", "THORNS", "أذى للأعداء الملاصقين لك", "Damages enemies touching you", 5),
        Info("doublepick", "✦", "DOUBLE PICK", "اختر ترقيتين الآن! (مرة واحدة فقط)", "Choose 2 upgrades now! (one-time only)", 1),
        Info("scavenger", "📦", "SCAVENGER", "فرصة سقوط التعزيزات +25% لكل مستوى", "Power-up drop chance +25% per level", 3)
    )
}
