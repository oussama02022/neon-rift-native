package com.oussama.neonrift

// adHelper.js texts (i18n keys adh_*, 12 languages; generated from the original i18n files). Missing keys fall back to English.
object AdHelperStrings {
    private val data = mapOf(
        "ar" to mapOf(
            "adh_title" to "مساعد الإعلانات",
            "adh_sub" to "شاهد إعلاناً قصيراً واحصل على مكافأة",
            "adh_gift" to "شظايا مجانية",
            "adh_boost" to "تعزيز الجولة",
            "adh_boost_desc" to "الجولة القادمة: شظايا ×1.5",
            "adh_boost_on" to "الجولة القادمة: شظايا ×1.5",
            "adh_armed" to "مفعّل للجولة القادمة",
            "adh_boost_armed" to "التعزيز مفعّل بالفعل للجولة القادمة",
            "adh_left" to "المتبقي اليوم: {n}/{m}",
            "adh_cap" to "بلغت الحد اليومي — عد غداً",
            "adh_wait" to "انتظر {n} ث"
        ),
        "en" to mapOf(
            "adh_title" to "Ad Helper",
            "adh_sub" to "Watch a short ad for a reward",
            "adh_gift" to "Free shards",
            "adh_boost" to "Run boost",
            "adh_boost_desc" to "Next run: ×1.5 shards",
            "adh_boost_on" to "Next run: ×1.5 shards",
            "adh_armed" to "Armed for next run",
            "adh_boost_armed" to "Boost already armed for your next run",
            "adh_left" to "Left today: {n}/{m}",
            "adh_cap" to "Daily limit reached — come back tomorrow",
            "adh_wait" to "Wait {n}s"
        ),
        "es" to mapOf(
            "adh_title" to "Ayuda con anuncios",
            "adh_sub" to "Mira un anuncio corto y gana un premio",
            "adh_gift" to "Fragmentos gratis",
            "adh_boost" to "Impulso de partida",
            "adh_boost_desc" to "Próxima partida: ×1.5 fragmentos",
            "adh_boost_on" to "Próxima partida: ×1.5 fragmentos",
            "adh_armed" to "Listo para la próxima partida",
            "adh_boost_armed" to "El impulso ya está activo para la próxima partida",
            "adh_left" to "Restantes hoy: {n}/{m}",
            "adh_cap" to "Límite diario alcanzado: vuelve mañana",
            "adh_wait" to "Espera {n} s"
        ),
        "zh" to mapOf(
            "adh_title" to "广告助手",
            "adh_sub" to "观看短广告获得奖励",
            "adh_gift" to "免费碎片",
            "adh_boost" to "本局加成",
            "adh_boost_desc" to "下一局：碎片 ×1.5",
            "adh_boost_on" to "下一局：碎片 ×1.5",
            "adh_armed" to "已为下一局激活",
            "adh_boost_armed" to "下一局已激活加成",
            "adh_left" to "今日剩余：{n}/{m}",
            "adh_cap" to "已达今日上限，明天再来",
            "adh_wait" to "请等待 {n} 秒"
        ),
        "ja" to mapOf(
            "adh_title" to "広告ヘルパー",
            "adh_sub" to "短い広告を見て報酬をゲット",
            "adh_gift" to "無料シャード",
            "adh_boost" to "ラン強化",
            "adh_boost_desc" to "次のラン：シャード×1.5",
            "adh_boost_on" to "次のラン：シャード×1.5",
            "adh_armed" to "次のランで有効",
            "adh_boost_armed" to "次のランの強化は既に有効です",
            "adh_left" to "今日の残り：{n}/{m}",
            "adh_cap" to "本日の上限です。また明日",
            "adh_wait" to "{n}秒お待ちください"
        ),
        "fr" to mapOf(
            "adh_title" to "Aide pubs",
            "adh_sub" to "Regardez une courte pub pour une récompense",
            "adh_gift" to "Éclats gratuits",
            "adh_boost" to "Boost de partie",
            "adh_boost_desc" to "Prochaine partie : éclats ×1,5",
            "adh_boost_on" to "Prochaine partie : éclats ×1,5",
            "adh_armed" to "Prêt pour la prochaine partie",
            "adh_boost_armed" to "Boost déjà actif pour la prochaine partie",
            "adh_left" to "Restants aujourd'hui : {n}/{m}",
            "adh_cap" to "Limite du jour atteinte — revenez demain",
            "adh_wait" to "Patientez {n} s"
        ),
        "pt" to mapOf(
            "adh_title" to "Ajuda de anúncios",
            "adh_sub" to "Assista a um anúncio curto e ganhe um prêmio",
            "adh_gift" to "Fragmentos grátis",
            "adh_boost" to "Impulso da partida",
            "adh_boost_desc" to "Próxima partida: fragmentos ×1,5",
            "adh_boost_on" to "Próxima partida: fragmentos ×1,5",
            "adh_armed" to "Ativo na próxima partida",
            "adh_boost_armed" to "Impulso já ativo para a próxima partida",
            "adh_left" to "Restantes hoje: {n}/{m}",
            "adh_cap" to "Limite diário atingido — volte amanhã",
            "adh_wait" to "Aguarde {n} s"
        ),
        "ru" to mapOf(
            "adh_title" to "Бонус за рекламу",
            "adh_sub" to "Посмотрите короткую рекламу и получите награду",
            "adh_gift" to "Бесплатные осколки",
            "adh_boost" to "Усиление забега",
            "adh_boost_desc" to "Следующий забег: осколки ×1.5",
            "adh_boost_on" to "Следующий забег: осколки ×1.5",
            "adh_armed" to "Активно на следующий забег",
            "adh_boost_armed" to "Усиление уже активно на следующий забег",
            "adh_left" to "Осталось сегодня: {n}/{m}",
            "adh_cap" to "Дневной лимит исчерпан — приходите завтра",
            "adh_wait" to "Подождите {n} с"
        ),
        "de" to mapOf(
            "adh_title" to "Werbehelfer",
            "adh_sub" to "Sieh dir ein kurzes Video für eine Belohnung an",
            "adh_gift" to "Gratis-Splitter",
            "adh_boost" to "Run-Boost",
            "adh_boost_desc" to "Nächster Run: ×1,5 Splitter",
            "adh_boost_on" to "Nächster Run: ×1,5 Splitter",
            "adh_armed" to "Für nächsten Run aktiviert",
            "adh_boost_armed" to "Boost für deinen nächsten Run bereits aktiviert",
            "adh_left" to "Heute übrig: {n}/{m}",
            "adh_cap" to "Tageslimit erreicht — komm morgen wieder",
            "adh_wait" to "Warte {n}s"
        ),
        "id" to mapOf(
            "adh_title" to "Bantuan Iklan",
            "adh_sub" to "Tonton iklan singkat untuk hadiah",
            "adh_gift" to "Pecahan gratis",
            "adh_boost" to "Boost run",
            "adh_boost_desc" to "Run berikutnya: ×1,5 pecahan",
            "adh_boost_on" to "Run berikutnya: ×1,5 pecahan",
            "adh_armed" to "Siap untuk run berikutnya",
            "adh_boost_armed" to "Boost sudah aktif untuk run berikutnya",
            "adh_left" to "Sisa hari ini: {n}/{m}",
            "adh_cap" to "Batas harian tercapai — kembali besok",
            "adh_wait" to "Tunggu {n}dtk"
        ),
        "hi" to mapOf(
            "adh_title" to "विज्ञापन हेल्पर",
            "adh_sub" to "इनाम के लिए छोटा विज्ञापन देखें",
            "adh_gift" to "फ्री शार्ड",
            "adh_boost" to "रन बूस्ट",
            "adh_boost_desc" to "अगला रन: ×1.5 शार्ड",
            "adh_boost_on" to "अगला रन: ×1.5 शार्ड",
            "adh_armed" to "अगले रन के लिए तैयार",
            "adh_boost_armed" to "बूस्ट पहले से अगले रन के लिए तैयार है",
            "adh_left" to "आज बचे: {n}/{m}",
            "adh_cap" to "आज की सीमा पूरी — कल आना",
            "adh_wait" to "{n}s रुकें"
        ),
        "tr" to mapOf(
            "adh_title" to "Reklam Yardımcısı",
            "adh_sub" to "Ödül için kısa bir reklam izle",
            "adh_gift" to "Bedava kristal",
            "adh_boost" to "Oyun güçlendirmesi",
            "adh_boost_desc" to "Sonraki oyun: ×1.5 kristal",
            "adh_boost_on" to "Sonraki oyun: ×1.5 kristal",
            "adh_armed" to "Sonraki oyun için hazır",
            "adh_boost_armed" to "Güçlendirme sonraki oyun için zaten hazır",
            "adh_left" to "Bugün kalan: {n}/{m}",
            "adh_cap" to "Günlük sınıra ulaşıldı — yarın tekrar gel",
            "adh_wait" to "{n}sn bekle"
        )
    )
    fun t(lang: String, key: String): String = data[lang]?.get(key) ?: data["en"]?.get(key) ?: key
}
