#include "AudioBridge.h"

#include <algorithm>
#include <cmath>

#include "game/Data.h"

namespace neon::audio {

static_assert(kWeaponSfxCount == kWeaponCount, "Weapon* sounds must stay in the same order/count as kWeapons[]");

bool AudioBridge::map(const Event& e, Sfx& sfx, int& variant) {
    variant = -1;
    switch (e.type) {
        case EvType::Shot:
            if (e.a >= KIND_WEAPON && e.a - KIND_WEAPON < kWeaponCount) sfx = (Sfx)((int)Sfx::WeaponShotgun + (e.a - KIND_WEAPON));
            else sfx = (e.flags & EV_BIG) ? Sfx::ShootBig : Sfx::Shoot;  // player.js: multi > 0
            return true;
        case EvType::EnemyHit: if (e.flags & EV_SILENT) return false; sfx = (e.flags & EV_CRIT) ? Sfx::Crit : Sfx::Hit; return true;
        case EvType::BossHit: sfx = Sfx::BossHit; return true;
        case EvType::EnemyKill: sfx = Sfx::EnemyDie; variant = e.a; return true;  // a = enemy type
        case EvType::PlayerHit: sfx = Sfx::PlayerHurt; return true;
        case EvType::BossKill: sfx = Sfx::BossDie; return true;
        case EvType::Explosion: if (e.flags & EV_SILENT) return false; sfx = Sfx::Explode; return true;
        case EvType::Cue: {
            static const Sfx cue[] = {Sfx::Dash, Sfx::DashReady, Sfx::ExtraEvent, Sfx::Coin, Sfx::SkinShield, Sfx::SkinBlock, Sfx::SkinPhase, Sfx::SkinPulse, Sfx::CompanionHit, Sfx::CompanionDown, Sfx::Default /* CUE_PROC */,
                                      Sfx::EnemyShoot, Sfx::BossShoot, Sfx::BossPhase, Sfx::NukeFire, Sfx::NukeReady, Sfx::MeteorWarn, Sfx::MeteorFall, Sfx::MeteorAlert,
                                      Sfx::WeaponCharge, Sfx::WeaponOut, Sfx::Power, Sfx::Default /* CUE_COMP_SND */, Sfx::Unlock, Sfx::MoveHum, Sfx::EnemySpawn, Sfx::BossRumble, Sfx::Heartbeat,
                                      Sfx::TankAim, Sfx::TankFire, Sfx::EnemySnipe, Sfx::EnemyDashWind, Sfx::EnemyStomp, Sfx::EnemyBuzz, Sfx::Synergy};
            static_assert(sizeof(cue) / sizeof(cue[0]) == kCueCount, "one sound per CueId");
            if (e.a == CUE_PROC) {  // weaponProcs.js sfx('proc_' + type)
                static const Sfx proc[] = {Sfx::ProcBleed, Sfx::ProcSlow, Sfx::ProcPoison, Sfx::ProcArc, Sfx::ProcPull, Sfx::ProcBurn, Sfx::ProcStun};
                if (e.flags < 1 || e.flags > 7) return false;
                sfx = proc[e.flags - 1];
                return true;
            }
            if (e.a == CUE_COMP_SND) {  // companionSfx.js: skill_<id> / drone_shot ... / comp_return
                if (e.flags < 0 || e.flags >= kCompSndCount) return false;
                sfx = (Sfx)((int)Sfx::CompSkillPixie + e.flags);  // the Sfx rows follow the CompSndId order
                return true;
            }
            if (e.a < 0 || e.a >= kCueCount) return false;
            sfx = cue[e.a];
            if (e.a == CUE_EXTRA_EVENT || e.a == CUE_SYNERGY) variant = e.flags;
            return true;
        }
        case EvType::LevelUp: sfx = Sfx::Level; return true;
        case EvType::PlayerDeath: sfx = Sfx::Gameover; return true;
        case EvType::WaveStart: sfx = (e.a > 0 && e.a % 10 == 0) ? Sfx::BossSpawn : Sfx::WaveComplete; return true;
        case EvType::OrbPickup:
            // Game emits r == 6 for XP orbs and r == 20 (+ pickup kind in a) for power-ups
            if (e.r < 10) { sfx = Sfx::Xp; return true; }
            if (e.a == PK_NOVA) sfx = Sfx::Explode;
            else if (e.a == PK_HEAL) sfx = Sfx::Heal;
            else sfx = Sfx::ExtraPickup;
            variant = e.a;
            return true;
        case EvType::Heal: case EvType::Teleport: return false;  // no dedicated sound in the original for these
    }
    return false;
}

void AudioBridge::consume(const std::vector<Event>& events, double nowMs, const Listener* l) {
    for (const Event& e : events) {
        Sfx s; int variant;
        if (!map(e, s, variant)) continue;
        float pan = 0, atten = 1;
        if (l && l->halfW > 0 && (Mixer::category(s) == 1 || s == Sfx::Explode)) {  // enemies, bosses, explosions: positional
            const float dx = (e.x - l->x) / l->halfW, dy = (e.y - l->y) / std::max(l->halfH, 1e-3f);
            pan = std::max(-.8f, std::min(.8f, dx * .8f));
            const float d = std::sqrt(dx * dx + dy * dy);
            atten = 1.0f - .4f * std::min(1.0f, d / 1.5f);  // never below 60 %: far enemies stay audible
        }
        if (e.type == EvType::Cue && e.a == CUE_COMP_SND) {  // owner: companion sounds are quieter, the phoenix (skill 11 / phoenix_call) most of all
            atten *= (e.flags == 11 || e.flags == CS_PHOENIX_CALL) ? .28f : .55f;
        }
        mixer_.trigger(s, nowMs, variant, pan, atten);
    }
}

}  // namespace neon::audio
