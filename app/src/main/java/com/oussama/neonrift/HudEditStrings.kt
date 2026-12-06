package com.oussama.neonrift

// Generated from the original i18n (12 languages): HUD customizer entry texts.
object HudEditStrings {
    private val data: Map<String, Map<String, String>> = mapOf(
        "ar" to mapOf(
            "hudEdit_btn" to "تخصيص أزرار وواجهة اللعب",
            "hudEdit_hint" to "حرّك أي زر أو واجهة داخل اللعب وغيّر حجمه وشفافيته بشكل منفصل.",
            "hud_ready" to "جاهز",
        ),
        "en" to mapOf(
            "hudEdit_btn" to "Customize in-game buttons & HUD",
            "hudEdit_hint" to "Move any in-game button or panel and set its size and opacity separately.",
            "hud_ready" to "READY",
        ),
        "es" to mapOf(
            "hud_ready" to "LISTO",
            "hudEdit_btn" to "Personalizar botones y HUD del juego",
            "hudEdit_hint" to "Mueve cualquier botón o panel del juego y ajusta su tamaño y opacidad por separado.",
        ),
        "zh" to mapOf(
            "hud_ready" to "就绪",
            "hudEdit_btn" to "自定义游戏内按钮和界面",
            "hudEdit_hint" to "移动任意游戏内按钮或面板，并单独调整其大小和不透明度。",
        ),
        "ja" to mapOf(
            "hud_ready" to "準備完了",
            "hudEdit_btn" to "ゲーム内ボタンとHUDをカスタマイズ",
            "hudEdit_hint" to "ゲーム内のボタンやパネルを移動し、サイズと不透明度を個別に設定できます。",
        ),
        "fr" to mapOf(
            "hud_ready" to "PRÊT",
            "hudEdit_btn" to "Personnaliser les boutons et l’interface en jeu",
            "hudEdit_hint" to "Déplacez n’importe quel bouton ou panneau en jeu et réglez séparément sa taille et son opacité.",
        ),
        "pt" to mapOf(
            "hud_ready" to "PRONTO",
            "hudEdit_btn" to "Personalizar botões e HUD do jogo",
            "hudEdit_hint" to "Mova qualquer botão ou painel do jogo e ajuste o tamanho e a opacidade separadamente.",
        ),
        "ru" to mapOf(
            "hud_ready" to "ГОТОВО",
            "hudEdit_btn" to "Настроить кнопки и интерфейс в игре",
            "hudEdit_hint" to "Перемещайте любую кнопку или панель в игре и настраивайте размер и прозрачность отдельно.",
        ),
        "de" to mapOf(
            "hudEdit_btn" to "Buttons & HUD im Spiel anpassen",
            "hudEdit_hint" to "Verschiebe jeden Button oder jedes Panel im Spiel und stelle Größe und Transparenz separat ein.",
            "hud_ready" to "BEREIT",
        ),
        "id" to mapOf(
            "hudEdit_btn" to "Atur tombol & HUD dalam game",
            "hudEdit_hint" to "Geser tombol atau panel apa pun dalam game, lalu atur ukuran dan opasitasnya secara terpisah.",
            "hud_ready" to "SIAP",
        ),
        "hi" to mapOf(
            "hudEdit_btn" to "गेम के बटन और HUD कस्टमाइज़ करें",
            "hudEdit_hint" to "किसी भी बटन या पैनल को हिलाएँ और उसका आकार व पारदर्शिता अलग से सेट करें।",
            "hud_ready" to "तैयार",
        ),
        "tr" to mapOf(
            "hudEdit_btn" to "Oyun içi butonları ve HUD'u özelleştir",
            "hudEdit_hint" to "Oyun içi buton veya panelleri taşı; boyut ve opaklığı ayrı ayrı ayarla.",
            "hud_ready" to "HAZIR",
        ),
    )
    fun t(lang: String, key: String): String = data[lang]?.get(key)?.takeIf { it.isNotEmpty() } ?: data["en"]?.get(key) ?: key
}
