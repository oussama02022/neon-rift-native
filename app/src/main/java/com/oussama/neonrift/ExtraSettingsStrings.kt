package com.oussama.neonrift

/** Owner additions to the settings (separate sound-group volumes, secondary-weapon fire mode) in the 12 languages. */
object ExtraSettingsStrings {
    private val T: Map<String, List<String>> = mapOf(
        "ar" to listOf(
            "صوت الأسلحة واللاعب",
            "صوت الأعداء والزعماء",
            "صوت الرفقاء",
            "صوت الواجهة",
            "نمط إطلاق السلاح الثانوي",
            "تلقائي",
            "يدوي",
            "مختلط",
            "يدوي: السلاح الثانوي لا يُطلق إلا عند الضغط على زر الإطلاق. مختلط: يُطلق تلقائياً ويمكنك الضغط لإطلاق إضافي.",
            "الاهتزاز عند الإصابة وقتل الزعيم",
            "شدّة اهتزاز الشاشة"
        ),
        "en" to listOf(
            "Weapons & player volume",
            "Enemies & bosses volume",
            "Companions volume",
            "Interface volume",
            "Secondary weapon fire mode",
            "Auto",
            "Manual",
            "Hybrid",
            "Manual: the secondary weapon only fires while you hold the fire button. Hybrid: it fires automatically and you can hold the button for extra shots.",
            "Vibration on hit and boss kill",
            "Screen shake"
        ),
        "es" to listOf(
            "Volumen de armas y jugador",
            "Volumen de enemigos y jefes",
            "Volumen de compañeros",
            "Volumen de la interfaz",
            "Modo de disparo del arma secundaria",
            "Auto",
            "Manual",
            "Híbrido",
            "Manual: el arma secundaria solo dispara mientras mantienes el botón. Híbrido: dispara sola y puedes mantener el botón para disparos extra.",
            "Vibración al recibir daño y al matar jefes",
            "Vibración de pantalla"
        ),
        "zh" to listOf(
            "武器与玩家音量",
            "敌人与首领音量",
            "伙伴音量",
            "界面音量",
            "副武器射击模式",
            "自动",
            "手动",
            "混合",
            "手动：仅在按住射击按钮时副武器才会开火。混合：自动开火，按住按钮可额外射击。",
            "受伤和击杀首领时震动",
            "屏幕震动强度"
        ),
        "ja" to listOf(
            "武器とプレイヤーの音量",
            "敵とボスの音量",
            "コンパニオンの音量",
            "UIの音量",
            "サブ武器の発射モード",
            "オート",
            "マニュアル",
            "ハイブリッド",
            "マニュアル：発射ボタンを押している間だけサブ武器が撃てます。ハイブリッド：自動で撃ち、ボタンで追加射撃ができます。",
            "被弾・ボス撃破時に振動",
            "画面の揺れ"
        ),
        "fr" to listOf(
            "Volume des armes et du joueur",
            "Volume des ennemis et boss",
            "Volume des compagnons",
            "Volume de l'interface",
            "Mode de tir de l'arme secondaire",
            "Auto",
            "Manuel",
            "Hybride",
            "Manuel : l'arme secondaire ne tire que lorsque vous maintenez le bouton de tir. Hybride : elle tire seule et vous pouvez maintenir le bouton pour des tirs supplémentaires.",
            "Vibration lors des dégâts et de la mort d'un boss",
            "Secousses de l'écran"
        ),
        "pt" to listOf(
            "Volume de armas e jogador",
            "Volume de inimigos e chefes",
            "Volume dos companheiros",
            "Volume da interface",
            "Modo de disparo da arma secundária",
            "Auto",
            "Manual",
            "Híbrido",
            "Manual: a arma secundária só dispara enquanto você segura o botão de tiro. Híbrido: dispara sozinha e você pode segurar o botão para tiros extras.",
            "Vibração ao ser atingido e ao derrotar chefes",
            "Tremor da tela"
        ),
        "ru" to listOf(
            "Громкость оружия и игрока",
            "Громкость врагов и боссов",
            "Громкость спутников",
            "Громкость интерфейса",
            "Режим стрельбы запасного оружия",
            "Авто",
            "Ручной",
            "Гибрид",
            "Ручной: запасное оружие стреляет только при зажатой кнопке огня. Гибрид: стреляет само, а зажатая кнопка даёт дополнительные выстрелы.",
            "Вибрация при уроне и убийстве босса",
            "Тряска экрана"
        ),
        "de" to listOf(
            "Lautstärke Waffen & Spieler",
            "Lautstärke Gegner & Bosse",
            "Lautstärke Begleiter",
            "Lautstärke Oberfläche",
            "Feuermodus der Nebenwaffe",
            "Auto",
            "Manuell",
            "Hybrid",
            "Manuell: Die Nebenwaffe feuert nur, solange du die Feuertaste hältst. Hybrid: Sie feuert automatisch, mit gehaltener Taste zusätzliche Schüsse.",
            "Vibration bei Treffern und Boss-Kills",
            "Bildschirmwackeln"
        ),
        "id" to listOf(
            "Volume senjata & pemain",
            "Volume musuh & bos",
            "Volume pendamping",
            "Volume antarmuka",
            "Mode tembak senjata sekunder",
            "Otomatis",
            "Manual",
            "Hibrida",
            "Manual: senjata sekunder hanya menembak saat tombol tembak ditahan. Hibrida: menembak otomatis, tahan tombol untuk tembakan tambahan.",
            "Getar saat terkena serangan dan bos mati",
            "Guncangan layar"
        ),
        "hi" to listOf(
            "हथियार और खिलाड़ी की आवाज़",
            "दुश्मन और बॉस की आवाज़",
            "साथियों की आवाज़",
            "इंटरफ़ेस की आवाज़",
            "सेकेंडरी हथियार का फ़ायर मोड",
            "ऑटो",
            "मैनुअल",
            "हाइब्रिड",
            "मैनुअल: सेकेंडरी हथियार तभी चलता है जब आप फ़ायर बटन दबाए रखते हैं। हाइब्रिड: यह अपने आप चलता है और बटन दबाने पर अतिरिक्त शॉट मिलते हैं।",
            "चोट लगने और बॉस के मरने पर कंपन",
            "स्क्रीन कंपन"
        ),
        "tr" to listOf(
            "Silah ve oyuncu sesi",
            "Düşman ve boss sesi",
            "Yoldaş sesi",
            "Arayüz sesi",
            "İkincil silah ateş modu",
            "Otomatik",
            "Manuel",
            "Hibrit",
            "Manuel: ikincil silah yalnızca ateş düğmesini basılı tuttuğunuzda ateş eder. Hibrit: otomatik ateş eder, düğmeye basılı tutarak ekstra atış yaparsınız.",
            "Hasar alınca ve boss ölünce titreşim",
            "Ekran sarsıntısı"
        ),
    )
    private val keys = listOf("sfxPlayerVolume", "sfxEnemyVolume", "sfxCompanionVolume", "sfxUiVolume", "fireMode_title", "fireMode_auto", "fireMode_manual", "fireMode_hybrid", "fireMode_hint", "haptics", "shakeIntensity")
    /** the text, or [k] itself when unknown */
    fun t(lang: String, k: String): String { val i = keys.indexOf(k); if (i < 0) return k; return (T[lang] ?: T["en"]!!)[i] }
}
