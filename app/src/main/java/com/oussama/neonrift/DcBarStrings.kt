package com.oussama.neonrift

/** Daily-challenge screen strings (dailyChallengeUI / i18n): subtitle, streak bar labels. */
object DcBarStrings {
    private val data = mapOf(
        "dc_streak" to mapOf(
            "ar" to "السلسلة",
            "en" to "Streak",
            "es" to "Racha",
            "zh" to "连续",
            "ja" to "連続",
            "fr" to "Série",
            "pt" to "Sequência",
            "ru" to "Серия",
            "de" to "Serie",
            "id" to "Beruntun",
            "hi" to "स्ट्रीक",
            "tr" to "Seri",
        ),
        "dc_best_streak" to mapOf(
            "ar" to "أفضل سلسلة",
            "en" to "Best Streak",
            "es" to "Mejor Racha",
            "zh" to "最佳连续",
            "ja" to "最高連続",
            "fr" to "Meilleure Série",
            "pt" to "Melhor Sequência",
            "ru" to "Лучшая Серия",
            "de" to "Beste Serie",
            "id" to "Beruntun Terbaik",
            "hi" to "बेस्ट स्ट्रीक",
            "tr" to "En İyi Seri",
        ),
        "dc_time_left" to mapOf(
            "ar" to "الوقت المتبقي",
            "en" to "Time Left",
            "es" to "Tiempo",
            "zh" to "剩余时间",
            "ja" to "残り時間",
            "fr" to "Temps Restant",
            "pt" to "Tempo",
            "ru" to "Время",
            "de" to "Verbleibende Zeit",
            "id" to "Sisa Waktu",
            "hi" to "बचा समय",
            "tr" to "Kalan Süre",
        ),
        "dc_sub" to mapOf(
            "ar" to "تحديات جديدة كل يوم — مكافآت حصرية",
            "en" to "New challenges every day — exclusive rewards",
            "es" to "Nuevos desafíos cada día — recompensas exclusivas",
            "zh" to "每天新挑战 — 独家奖励",
            "ja" to "毎日新しいチャレンジ — 限定報酬",
            "fr" to "Nouveaux défis chaque jour — récompenses exclusives",
            "pt" to "Novos desafios todos os dias — recompensas exclusivas",
            "ru" to "Новые испытания каждый день — эксклюзивные награды",
            "de" to "Jeden Tag neue Aufgaben — exklusive Belohnungen",
            "id" to "Tantangan baru setiap hari — hadiah eksklusif",
            "hi" to "हर दिन नए चैलेंज — खास इनाम",
            "tr" to "Her gün yeni görevler — özel ödüller",
        ),
        "dc_play_now" to mapOf(
            "ar" to "العب الآن", "en" to "Play Now", "es" to "Jugar Ahora", "zh" to "立即游玩", "ja" to "今すぐプレイ", "fr" to "Jouer",
            "pt" to "Jogar Agora", "ru" to "Играть", "de" to "Jetzt spielen", "id" to "Main Sekarang", "hi" to "अभी खेलें", "tr" to "Şimdi Oyna",
        ),
    )
    fun t(lang: String, key: String): String = data[key]?.get(lang) ?: data[key]?.get("en") ?: key
}
