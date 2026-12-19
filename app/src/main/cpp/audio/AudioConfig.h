#pragma once
// Part E (audio) — sound names and per-sound rules, ported literally from js/systems/audio.js:
//   _CFG   : [minimum gap in ms, priority 0 low · 1 normal · 2 high (never dropped)]
//   _DUCK  : [music gain while the sound plays, hold seconds]
//   _FIXED_PITCH : sounds that never get the ±5% random pitch.
// The order of the Weapon* entries matches kWeapons[] (shotgun … rift) so a weapon index maps to a Sfx by offset.
#include <cstdint>

namespace neon::audio {

// X(EnumName, "js name", minGapMs, priority)
#define NEON_SFX_LIST(X)                                                                                              \
    X(Default, "_default", 0, 1)                                                                                      \
    X(Click, "click", 25, 0) X(MenuHover, "menu_hover", 60, 0) X(MenuOpen, "menu_open", 60, 0) X(MenuClose, "menu_close", 60, 0) \
    X(Shoot, "shoot", 75, 1) X(ShootBig, "shoot_big", 90, 1)                                                          \
    X(WeaponShotgun, "weapon_shotgun", 100, 1) X(WeaponSmg, "weapon_smg", 80, 1) X(WeaponFlame, "weapon_flame", 110, 0) \
    X(WeaponRailgun, "weapon_railgun", 90, 1) X(WeaponCryo, "weapon_cryo", 90, 1) X(WeaponRocket, "weapon_rocket", 90, 1) \
    X(WeaponDisc, "weapon_disc", 90, 1) X(WeaponChain, "weapon_chain", 90, 1) X(WeaponSwarm, "weapon_swarm", 100, 0)   \
    X(WeaponGrenade, "weapon_grenade", 90, 1) X(WeaponSniper, "weapon_sniper", 90, 1) X(WeaponRift, "weapon_rift", 90, 1) \
    X(ProcBurn, "proc_burn", 150, 0) X(ProcSlow, "proc_slow", 150, 0) X(ProcPull, "proc_pull", 110, 1)                \
    X(ProcStun, "proc_stun", 150, 0) X(ProcArc, "proc_arc", 140, 0) X(ProcBleed, "proc_bleed", 150, 0)                \
    X(ProcPoison, "proc_poison", 150, 0) X(ProcKnock, "proc_knock", 150, 0)                                           \
    X(Hit, "hit", 80, 1) X(Crit, "crit", 90, 1) X(BossHit, "boss_hit", 100, 1) X(EnemyDie, "enemy_die", 85, 1)        \
    X(Explode, "explode", 130, 1) X(EnemyShoot, "enemy_shoot", 160, 0) X(BossShoot, "boss_shoot", 180, 0)             \
    X(Xp, "xp", 75, 0) X(Coin, "coin", 75, 0) X(CompanionHit, "companion_hit", 140, 0) X(Dash, "dash", 100, 1) X(DashReady, "dash_ready", 0, 2) \
    X(Heal, "heal", 90, 1) X(Lifesteal, "lifesteal", 150, 0)                                                          \
    X(SkinShield, "skin_shield", 80, 1) X(SkinBlock, "skin_block", 80, 1) X(SkinPhase, "skin_phase", 80, 1) X(SkinPulse, "skin_pulse", 80, 2) \
    X(Synergy, "synergy", 120, 1) X(MoveHum, "move_hum", 260, 0) X(Heartbeat, "heartbeat", 300, 1) X(EnemySpawn, "enemy_spawn", 140, 0) X(TankAim, "tank_aim", 700, 1) X(TankFire, "tank_fire", 250, 1) X(EnemySnipe, "enemy_snipe", 220, 0) X(EnemyDashWind, "enemy_dash", 250, 0) X(EnemyStomp, "enemy_stomp", 260, 0) X(EnemyBuzz, "enemy_buzz", 650, 0) X(BossRumble, "boss_rumble", 500, 0) X(ExtraPickup, "extra_pickup", 0, 2) X(ExtraEvent, "extra_event", 0, 2) X(PlayerHurt, "player_hurt", 140, 2)       \
    X(BossSpawn, "boss_spawn", 0, 2) X(BossPhase, "boss_phase", 0, 2) X(BossDie, "boss_die", 0, 2)                    \
    X(NukeFire, "nuke_fire", 0, 2) X(NukeReady, "nuke_ready", 0, 2) X(Nuke, "nuke", 100, 2)                           \
    X(Gameover, "gameover", 0, 2) X(Level, "level", 0, 2) X(LevelWin, "level_win", 0, 2) X(LevelLose, "level_lose", 0, 2) \
    X(WaveComplete, "wave_complete", 0, 2) X(Achievement, "achievement", 0, 2) X(StreakMilestone, "streak_milestone", 0, 2) \
    X(CompanionDown, "companion_down", 0, 2) X(FullHeal, "full_heal", 0, 2)                                           \
    X(MeteorWarn, "meteor_warn", 200, 0) X(MeteorFall, "meteor_fall", 180, 0) X(MeteorAlert, "meteor_alert", 0, 2)    \
    X(Unlock, "unlock", 0, 1) X(Power, "power", 0, 1) X(WeaponEquip, "weapon_equip", 0, 1) X(WeaponSwap, "weapon_swap", 0, 1) \
    X(WeaponOut, "weapon_out", 0, 1) X(WeaponCharge, "weapon_charge", 0, 1) X(WeaponDiscard, "weapon_discard", 0, 1) X(Error, "error", 0, 1) \
    X(BiomeRift, "biome_rift", 0, 1) X(BiomeVolcanic, "biome_volcanic", 0, 1) X(BiomeFrozen, "biome_frozen", 0, 1) X(BiomeVoid, "biome_void", 0, 1) X(RiftCharge, "rift_charge", 0, 2) X(RiftBurst, "rift_burst", 0, 2) \
    X(CompSkillPixie, "companions/skill_pixie", 600, 2) X(CompSkillDrone, "companions/skill_drone", 600, 2) X(CompSkillFirefly, "companions/skill_firefly", 600, 2) X(CompSkillMedic, "companions/skill_medic", 600, 2) \
    X(CompSkillAegis, "companions/skill_aegis", 600, 2) X(CompSkillBat, "companions/skill_bat", 600, 2) X(CompSkillWolf, "companions/skill_wolf", 600, 2) X(CompSkillFrost, "companions/skill_frost", 600, 2) \
    X(CompSkillMortar, "companions/skill_mortar", 600, 2) X(CompSkillOwl, "companions/skill_owl", 600, 2) X(CompSkillTesla, "companions/skill_tesla", 600, 2) X(CompSkillPhoenix, "companions/skill_phoenix", 600, 2) \
    X(CompDroneShot, "companions/drone_shot", 130, 0) X(CompFireflyShot, "companions/firefly_shot", 130, 0) X(CompWolfBite, "companions/wolf_bite", 200, 0) X(CompBatSwoop, "companions/bat_swoop", 200, 0) X(CompOwlShot, "companions/owl_shot", 200, 0) X(CompMortarFire, "companions/mortar_fire", 250, 0) \
    X(CompTeslaZap, "companions/tesla_zap", 220, 0) X(CompFrostNova, "companions/frost_nova", 400, 2) X(CompPhoenixCall, "companions/phoenix_call", 400, 2) X(CompMedicHeal, "companions/medic_heal", 400, 2) X(CompAegisBlock, "companions/aegis_block", 120, 0) X(CompCompReturn, "companions/comp_return", 0, 2)

enum class Sfx : std::uint8_t {
#define X(id, name, gap, prio) id,
    NEON_SFX_LIST(X)
#undef X
    Count
};

struct SfxCfg { const char* name; int gapMs; int prio; };

inline constexpr SfxCfg kSfxCfg[(int)Sfx::Count] = {
#define X(id, name, gap, prio) {name, gap, prio},
    NEON_SFX_LIST(X)
#undef X
};

inline constexpr int kWeaponSfxCount = 12;  // WeaponShotgun .. WeaponRift == kWeapons[0..11]

struct Duck { float amount, hold; };
inline constexpr Duck duckFor(Sfx s) {
    switch (s) {
        case Sfx::BossSpawn: return {.5f, 1.4f};   case Sfx::BossPhase: return {.6f, .6f};
        case Sfx::BossDie: return {.4f, 1.8f};     case Sfx::Level: return {.65f, .4f};
        case Sfx::LevelWin: return {.55f, 1.1f};   case Sfx::LevelLose: return {.55f, 1.0f};
        case Sfx::Gameover: return {.45f, 1.4f};   case Sfx::NukeFire: return {.35f, 2.0f};
        case Sfx::MeteorAlert: return {.7f, .8f};  default: return {1.0f, 0};
    }
}

inline constexpr bool fixedPitch(Sfx s) {
    switch (s) {
        case Sfx::Achievement: case Sfx::Level: case Sfx::WaveComplete: case Sfx::LevelWin: case Sfx::LevelLose:
        case Sfx::Unlock: case Sfx::Heal: case Sfx::FullHeal: case Sfx::Power: case Sfx::StreakMilestone:
        case Sfx::NukeReady: case Sfx::WeaponEquip: case Sfx::WeaponSwap: case Sfx::MenuOpen: case Sfx::MenuClose:
        case Sfx::Coin: case Sfx::Lifesteal: case Sfx::BiomeRift: case Sfx::BiomeFrozen: return true;
        default: return false;
    }
}

// Stand-ins while a sound has no file of its own (E3). Only the 10 effects of assets/sfx exist; every other sound the
// event bridge can ask for reuses the closest one, which is exactly what the old Kotlin SoundPool player did
// (shoot for every shot, hit for boss hits, player_hurt on death, xp for every pickup). Returns Count when there is none.
// A real file for the sound always wins: Mixer::applyFallbacks() only fills gaps.
inline constexpr Sfx fallbackFor(Sfx s) {
    if (s >= Sfx::WeaponShotgun && s <= Sfx::WeaponRift) return Sfx::Shoot;
    switch (s) {
        case Sfx::ShootBig: return Sfx::Shoot;
        case Sfx::Crit: case Sfx::BossHit: return Sfx::Hit;
        case Sfx::Gameover: return Sfx::PlayerHurt;
        case Sfx::Heal: case Sfx::ExtraPickup: return Sfx::Xp;
        case Sfx::Explode: return Sfx::EnemyDie;
        default: return Sfx::Count;
    }
}

}  // namespace neon::audio
