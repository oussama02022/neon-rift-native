package com.oussama.neonrift

// Generated: daily-reward texts (12 languages) from the original i18n.
object DailyStrings {
    private val data: Map<String, Map<String, String>> = mapOf(
        "ar" to mapOf(
            "daily_title" to "المكافآت اليومية",
            "daily_claim" to "استلم",
            "daily_wait" to "انتظر",
            "daily_available" to "متاح الآن!",
            "daily_first_time" to "ابدأ رحلتك!",
            "daily_day_short" to "يوم",
            "daily_streak" to "التقدم"
        ),
        "en" to mapOf(
            "daily_title" to "Daily Rewards",
            "daily_claim" to "Claim",
            "daily_wait" to "Wait",
            "daily_available" to "Available!",
            "daily_first_time" to "Begin!",
            "daily_day_short" to "Day",
            "daily_streak" to "Progress"
        ),
        "es" to mapOf(
            "daily_title" to "Recompensas Diarias",
            "daily_claim" to "Reclamar",
            "daily_wait" to "Espera",
            "daily_available" to "¡Disponible!",
            "daily_first_time" to "¡Empieza ya!",
            "daily_day_short" to "Día",
            "daily_streak" to "Progreso"
        ),
        "zh" to mapOf(
            "daily_title" to "每日奖励",
            "daily_claim" to "领取",
            "daily_wait" to "等待",
            "daily_available" to "可用！",
            "daily_first_time" to "开始吧！",
            "daily_day_short" to "天",
            "daily_streak" to "进度"
        ),
        "ja" to mapOf(
            "daily_title" to "デイリー報酬",
            "daily_claim" to "受取",
            "daily_wait" to "待機",
            "daily_available" to "利用可能！",
            "daily_first_time" to "始めよう！",
            "daily_day_short" to "日",
            "daily_streak" to "進捗"
        ),
        "fr" to mapOf(
            "daily_title" to "Récompenses Quotidiennes",
            "daily_claim" to "Réclamer",
            "daily_wait" to "Attendre",
            "daily_available" to "Disponible !",
            "daily_first_time" to "Commencez !",
            "daily_day_short" to "Jour",
            "daily_streak" to "Progression"
        ),
        "pt" to mapOf(
            "daily_title" to "Recompensas Diárias",
            "daily_claim" to "Resgatar",
            "daily_wait" to "Aguardar",
            "daily_available" to "Disponível!",
            "daily_first_time" to "Comece já!",
            "daily_day_short" to "Dia",
            "daily_streak" to "Progresso"
        ),
        "ru" to mapOf(
            "daily_title" to "Ежедневные Награды",
            "daily_claim" to "Забрать",
            "daily_wait" to "Ждать",
            "daily_available" to "Доступно!",
            "daily_first_time" to "Начните!",
            "daily_day_short" to "День",
            "daily_streak" to "Прогресс"
        ),
        "de" to mapOf(
            "daily_title" to "Tägliche Belohnungen",
            "daily_claim" to "Abholen",
            "daily_wait" to "Warten",
            "daily_available" to "Verfügbar!",
            "daily_first_time" to "Los geht's!",
            "daily_day_short" to "Tag",
            "daily_streak" to "Fortschritt"
        ),
        "id" to mapOf(
            "daily_title" to "Hadiah Harian",
            "daily_claim" to "Ambil",
            "daily_wait" to "Tunggu",
            "daily_available" to "Tersedia!",
            "daily_first_time" to "Mulai!",
            "daily_day_short" to "Hari",
            "daily_streak" to "Progres"
        ),
        "hi" to mapOf(
            "daily_title" to "डेली इनाम",
            "daily_claim" to "लें",
            "daily_wait" to "रुकें",
            "daily_available" to "उपलब्ध!",
            "daily_first_time" to "शुरू करें!",
            "daily_day_short" to "दिन",
            "daily_streak" to "प्रगति"
        ),
        "tr" to mapOf(
            "daily_title" to "Günlük Ödüller",
            "daily_claim" to "Al",
            "daily_wait" to "Bekle",
            "daily_available" to "Hazır!",
            "daily_first_time" to "Başla!",
            "daily_day_short" to "Gün",
            "daily_streak" to "İlerleme"
        )
    )
    fun t(lang: String, key: String): String = data[lang]?.get(key)?.takeIf { it.isNotEmpty() } ?: data["en"]?.get(key) ?: key
}
