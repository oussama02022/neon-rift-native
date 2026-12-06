package com.oussama.neonrift

/** Platform JNI owned by track G (kept out of NativeGameView, which belongs to another track). */
object NativePlatform {
    init {
        System.loadLibrary("neonrift")
    }

    /** Story progress text from GameState.h (saveStory). */
    @JvmStatic external fun nativeStorySave(): String

    /** Loads text produced by [nativeStorySave]; false when invalid (state stays at defaults). */
    @JvmStatic external fun nativeStoryLoad(text: String): Boolean

    /** Daily challenges (Challenges.h): `last` = "k=v;k=v" smart-value memory; returns challenge lines then "LAST|k=v;..." */
    @JvmStatic external fun nativeChallengeGenerate(seed: Long, last: String): String

    /** Starts the engine on one challenge line; the game view must already exist (call right after creating it). */
    @JvmStatic external fun nativeStartChallenge(line: String, seed: Int): Boolean

    /** [active, done, failed, time, kills, bossKills, rounds, shards, noDamageRounds, goal0, goal1] */
    @JvmStatic external fun nativeChallengeState(): FloatArray

    /** Revives the dead player (full HP, 3 s invulnerability, clears the area). False when the run cannot be revived. */
    @JvmStatic external fun nativeRevive(): Boolean
    /** meta.js upgrade levels in MetaData.list order. */
    @JvmStatic external fun nativeSetMeta(levels: IntArray)
    /** Shards earned by the current run in the native economy (kills, waves, coins, events). */
    @JvmStatic external fun nativeRunShards(): Float
    /** Wave-start counter of a saveable endless run (-1 when the run is not saveable). */
    @JvmStatic external fun nativeRunSaveSeq(): Int
    @JvmStatic external fun nativeRunSave(): String
    @JvmStatic external fun nativeRunLoad(text: String): Boolean
}
