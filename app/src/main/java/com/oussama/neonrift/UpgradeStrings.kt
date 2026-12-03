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
        // Perks (js/systems/perks.js) — same order as the native enum
        Info("streak", "🔥", "KILL STREAK", "كل قتل متتالٍ يرفع ضررك +1.2% لكل مستوى (حتى 10 طبقات)، وتتلاشى بعد 3ث بلا قتل", "Each consecutive kill adds +1.2% damage per level (up to 10 stacks); fades after 3s without a kill", 5),
        Info("brainchip", "🧠", "BRAIN CHIP", "خبرة +8% لكل مستوى", "XP gain +8% per level", 5),
        Info("plating", "🛡️", "DAMAGE PLATING", "ضرر مُستلَم −4% لكل مستوى (حتى −20%)", "Damage taken −4% per level (up to −20%)", 5),
        Info("adrenaline", "💉", "ADRENALINE", "تحت 40% صحة: إطلاق أسرع 8% لكل مستوى", "Below 40% HP: fire rate +8% per level", 5),
        Info("surge", "✨", "LEVEL SURGE", "عند رفع المستوى تُشفى 10% من صحتك لكل مستوى", "Heal 10% max HP on level-up per level", 5),
        Info("orbmagnet", "🌠", "PERMANENT ORB MAGNET", "مدى جذب الأوربات +25% لكل مستوى فوق مداك الحالي (دون تجاوز الحد الأقصى)", "Orb pull range +25% per level on top of your current range (never above the hard cap)", 5)
    )
}
