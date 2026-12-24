#pragma once
#include <array>
namespace lootbeams::midget {
struct BonusDrops {
    bool armor = false;
    bool melee = false;
};
inline constexpr std::array<unsigned, 3> weaponCounts{2, 3, 3};  // legendary, epic, rare
inline constexpr unsigned requiredWeapons = weaponCounts[0] + weaponCounts[1] + weaponCounts[2];
struct DifficultyMultipliers {
    float health;
    float damage;
};
// Fallout 4 DifficultyLevel: 0 Very Easy, 1 Easy, 2 Normal, 3 Hard,
// 4 Very Hard, 5 Survival, 6 True Survival. Damage follows vanilla
// Health and attack are midget-specific multipliers. The normal game difficulty\n// multiplier is applied separately by Fallout 4, so this avoids double scaling.
constexpr DifficultyMultipliers difficultyMultipliers(int difficulty) {
    switch (difficulty) {
        case 0: return {0.75f, 0.75f};
        case 1: return {0.90f, 0.85f};
        case 2: return {1.00f, 1.00f};
        case 3: return {1.25f, 1.15f};
        case 4: return {1.50f, 1.30f};
        case 5: return {1.75f, 1.50f};
        case 6: return {1.75f, 1.50f};
        default: return {1.00f, 1.00f};
    }
}
// Four ammo stacks cover half of the eight guaranteed weapons. Optional armor and
// melee drops consume a share of that budget, rather than inflating ammunition.
constexpr unsigned ammoStacks(BonusDrops bonus) {
    const unsigned reductions = static_cast<unsigned>(bonus.armor) + static_cast<unsigned>(bonus.melee);
    return reductions >= requiredWeapons / 2 ? 0 : requiredWeapons / 2 - reductions;
}
}  // namespace lootbeams::midget
