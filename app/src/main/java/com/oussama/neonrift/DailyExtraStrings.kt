package com.oussama.neonrift

// Generated: extra daily-rewards texts (12 languages) from the original i18n.
object DailyExtraStrings {
    private val data: Map<String, Map<String, String>> = mapOf(
        "ar" to mapOf(
            "daily_streak_days" to "{n} يوم متتالي",
            "daily_streak_bonus" to "مكافأة السلسلة +{p}% (الحد {m}%)",
            "daily_big_in" to "الجائزة الكبرى بعد {n} يوم",
            "daily_big_today" to "جائزة كبرى اليوم!",
            "daily_wait_short" to "انتظر...",
            "daily_streak" to "التقدم"
        ),
        "en" to mapOf(
            "daily_streak_days" to "{n}-day streak",
            "daily_streak_bonus" to "Streak bonus +{p}% (max {m}%)",
            "daily_big_in" to "Big reward in {n} days",
            "daily_big_today" to "Big reward today!",
            "daily_wait_short" to "Wait...",
            "daily_streak" to "Progress"
        ),
        "es" to mapOf(
            "daily_streak_days" to "Racha de {n} días",
            "daily_streak_bonus" to "Bono de racha +{p}% (máx. {m}%)",
            "daily_big_in" to "Gran premio en {n} días",
            "daily_big_today" to "¡Gran premio hoy!",
            "daily_wait_short" to "Espera...",
            "daily_streak" to "Progreso"
        ),
        "zh" to mapOf(
            "daily_streak_days" to "连续 {n} 天",
            "daily_streak_bonus" to "连续奖励 +{p}%（上限 {m}%）",
            "daily_big_in" to "{n} 天后有大奖",
            "daily_big_today" to "今天有大奖！",
            "daily_wait_short" to "等待...",
            "daily_streak" to "进度"
        ),
        "ja" to mapOf(
            "daily_streak_days" to "{n}日連続",
            "daily_streak_bonus" to "ストリークボーナス +{p}%（最大 {m}%）",
            "daily_big_in" to "大報酬まであと{n}日",
            "daily_big_today" to "今日は大報酬！",
            "daily_wait_short" to "待機...",
            "daily_streak" to "進捗"
        ),
        "fr" to mapOf(
            "daily_streak_days" to "Série de {n} jours",
            "daily_streak_bonus" to "Bonus de série +{p}% (max {m}%)",
            "daily_big_in" to "Gros lot dans {n} j",
            "daily_big_today" to "Gros lot aujourd'hui !",
            "daily_wait_short" to "Attente...",
            "daily_streak" to "Progression"
        ),
        "pt" to mapOf(
            "daily_streak_days" to "Sequência de {n} dias",
            "daily_streak_bonus" to "Bônus de sequência +{p}% (máx. {m}%)",
            "daily_big_in" to "Grande prêmio em {n} dias",
            "daily_big_today" to "Grande prêmio hoje!",
            "daily_wait_short" to "Aguardar...",
            "daily_streak" to "Progresso"
        ),
        "ru" to mapOf(
            "daily_streak_days" to "Серия: {n} дн.",
            "daily_streak_bonus" to "Бонус серии +{p}% (макс. {m}%)",
            "daily_big_in" to "Крупный приз через {n} дн.",
            "daily_big_today" to "Крупный приз сегодня!",
            "daily_wait_short" to "Ждать...",
            "daily_streak" to "Прогресс"
        ),
        "de" to mapOf(
            "daily_streak_days" to "{n}-Tage-Serie",
            "daily_streak_bonus" to "Serienbonus +{p}% (max. {m}%)",
            "daily_big_in" to "Große Belohnung in {n} Tagen",
            "daily_big_today" to "Heute große Belohnung!",
            "daily_wait_short" to "Warten...",
            "daily_streak" to "Fortschritt"
        ),
        "id" to mapOf(
            "daily_streak_days" to "Beruntun {n} hari",
            "daily_streak_bonus" to "Bonus beruntun +{p}% (maks {m}%)",
            "daily_big_in" to "Hadiah besar dalam {n} hari",
            "daily_big_today" to "Hadiah besar hari ini!",
            "daily_wait_short" to "Tunggu...",
            "daily_streak" to "Progres"
        ),
        "hi" to mapOf(
            "daily_streak_days" to "{n} दिन की स्ट्रीक",
            "daily_streak_bonus" to "स्ट्रीक बोनस +{p}% (अधिकतम {m}%)",
            "daily_big_in" to "{n} दिन में बड़ा इनाम",
            "daily_big_today" to "आज बड़ा इनाम!",
            "daily_wait_short" to "रुकें...",
            "daily_streak" to "प्रगति"
        ),
        "tr" to mapOf(
            "daily_streak_days" to "{n} günlük seri",
            "daily_streak_bonus" to "Seri bonusu +%{p} (maks. %{m})",
            "daily_big_in" to "{n} gün sonra büyük ödül",
            "daily_big_today" to "Bugün büyük ödül!",
            "daily_wait_short" to "Bekle...",
            "daily_streak" to "İlerleme"
        )
    )
    fun t(lang: String, key: String): String = data[lang]?.get(key)?.takeIf { it.isNotEmpty() } ?: data["en"]?.get(key) ?: key
}
