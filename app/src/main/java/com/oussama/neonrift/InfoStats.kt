package com.oussama.neonrift

/** Generated from config.js ENEMY_TYPES / BOSSES: values shown by the info cards (info.js infoCreateEnemyCard / infoCreateBossCard). */
object InfoStats {
    /** hp, speed, dmg, touchDmg, bulletDmg */
    val enemy = mapOf(
        "chaser" to intArrayOf(45, 78, 12, 3, 0),
        "speeder" to intArrayOf(28, 155, 8, 2, 0),
        "swarm" to intArrayOf(18, 105, 5, 2, 0),
        "shooter" to intArrayOf(65, 62, 10, 3, 8),
        "tank" to intArrayOf(200, 40, 20, 7, 0),
        "bomber" to intArrayOf(55, 95, 8, 5, 0),
        "splitter" to intArrayOf(85, 70, 11, 3, 0),
        "sniper" to intArrayOf(50, 48, 16, 4, 15),
        "orbiter" to intArrayOf(60, 120, 12, 3, 10),
        "healer" to intArrayOf(75, 55, 6, 2, 0),
        "ghost" to intArrayOf(55, 65, 14, 4, 0),
        "elite" to intArrayOf(150, 88, 22, 5, 0),
        "dasher" to intArrayOf(70, 70, 18, 6, 0),
        "berserker" to intArrayOf(60, 72, 12, 4, 0),
        "minelayer" to intArrayOf(60, 58, 10, 3, 18),
        "vortex" to intArrayOf(90, 50, 8, 3, 0),
        "lancer" to intArrayOf(70, 55, 16, 4, 14),
        "hive" to intArrayOf(170, 36, 10, 5, 0),
    )
    /** speed, bulletDmg, touchDmg per boss index */
    val boss = listOf(
        intArrayOf(35, 12, 7),
        intArrayOf(40, 12, 7),
        intArrayOf(38, 13, 7),
        intArrayOf(32, 11, 7),
        intArrayOf(42, 13, 7),
        intArrayOf(38, 12, 7),
        intArrayOf(36, 14, 7),
        intArrayOf(40, 14, 7),
        intArrayOf(34, 14, 7),
        intArrayOf(30, 13, 7),
        intArrayOf(42, 13, 7),
        intArrayOf(28, 13, 7),
        intArrayOf(44, 14, 7),
        intArrayOf(34, 13, 7),
        intArrayOf(40, 15, 7),
        intArrayOf(38, 15, 7),
        intArrayOf(42, 14, 7),
        intArrayOf(40, 15, 7),
        intArrayOf(36, 15, 7),
        intArrayOf(45, 15, 7),
    )
}
