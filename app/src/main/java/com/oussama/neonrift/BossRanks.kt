package com.oussama.neonrift

// Generated from systems/expansion.js boss ranking; index = BOSSES index (InfoData boss_<i>).
object BossRanks {
    val endless = listOf("[D #20]", "[D #19]", "[D #18]", "[D #17]", "[D #16]", "[C #15]", "[C #14]", "[C #13]", "[C #12]", "[C #11]", "[B #9]", "[B #10]", "[B #7]", "[B #8]", "[A #6]", "[A #5]", "[A #4]", "[S #3]", "[S #2]", "[SS #1]")
    fun name(lang: String, i: Int): String? {
        val e = InfoData.bosses.firstOrNull { it.id == "boss_$i" } ?: return null
        return (e.names[lang] ?: e.names["en"] ?: return null) + " " + endless.getOrElse(i) { "" }
    }
}
