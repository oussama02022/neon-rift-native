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
        Info("xpboost", "📚", "DATA SIPHON", "مؤقت — XP مضاعف", "Temp — bonus XP", 5)
    )
}
