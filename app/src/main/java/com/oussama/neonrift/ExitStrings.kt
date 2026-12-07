package com.oussama.neonrift

/** Generated from the original i18n (exitConfirmTitle / exitConfirmMsg / exitYes / exitNo). */
object ExitStrings {
    private val d = mapOf(
        "ar" to arrayOf("تأكيد الخروج", "هل أنت متأكد أنك تريد الخروج من اللعبة؟", "نعم، اخرج", "إلغاء"),
        "en" to arrayOf("Confirm Exit", "Are you sure you want to exit the game?", "Yes, Exit", "Cancel"),
        "es" to arrayOf("Confirmar Salida", "¿Estás seguro de que quieres salir del juego?", "Sí, Salir", "Cancelar"),
        "zh" to arrayOf("确认退出", "你确定要退出游戏吗？", "是，退出", "取消"),
        "ja" to arrayOf("終了確認", "本当にゲームを終了しますか？", "はい、終了", "キャンセル"),
        "fr" to arrayOf("Confirmer la Sortie", "Êtes-vous sûr de vouloir quitter le jeu ?", "Oui, Quitter", "Annuler"),
        "pt" to arrayOf("Confirmar Saída", "Tem certeza de que deseja sair do jogo?", "Sim, Sair", "Cancelar"),
        "ru" to arrayOf("Подтверждение Выхода", "Вы уверены, что хотите выйти из игры?", "Да, выйти", "Отмена"),
        "de" to arrayOf("Beenden bestätigen", "Möchtest du das Spiel wirklich beenden?", "Ja, beenden", "Abbrechen"),
        "id" to arrayOf("Konfirmasi Keluar", "Yakin ingin keluar dari game?", "Ya, Keluar", "Batal"),
        "hi" to arrayOf("बाहर निकलना पक्का करें", "क्या आप सच में गेम से बाहर निकलना चाहते हैं?", "हाँ, निकलें", "रद्द करें"),
        "tr" to arrayOf("Çıkışı Onayla", "Oyundan çıkmak istediğine emin misin?", "Evet, Çık", "İptal"),
    )
    /** 0 title, 1 message, 2 yes, 3 no */
    fun t(lang: String, i: Int) = (d[lang] ?: d["en"]!!)[i]
}
