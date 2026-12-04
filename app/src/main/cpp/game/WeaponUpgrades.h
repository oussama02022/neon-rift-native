// Meta weapon upgrades bought in the shop (WEAPON_UPGRADE_DEFS and weaponUpgradesPostFire in js/systems/meta.js).
// Levels are indexed [weapon in kWeapons order][upgrade in WeaponData.kt order], 0..5.
// Ported here: the upgrades whose effect exists in the native weapon model (see plan section 6 for the rest).
#pragma once

#include <algorithm>

namespace neon {

inline constexpr int kWeaponUpSlots = 3, kWeaponUpMax = 5;
inline constexpr int kWeaponUpSteps[kWeaponUpMax] = {1, 1, 2, 2, 3};     // slug, cryo shards
inline constexpr int kWeaponUpPellets[kWeaponUpMax] = {1, 2, 2, 3, 3};   // shotgun pellets
inline int weaponUpStep(const int (&table)[kWeaponUpMax], int level) { return level > 0 ? table[std::min(level, kWeaponUpMax) - 1] : 0; }

}  // namespace neon
