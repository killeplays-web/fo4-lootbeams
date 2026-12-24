#pragma once
#include <array>
namespace lootbeams::midget {
struct BonusDrops {
    bool armor = false;
    bool melee = false;
};
inline constexpr std::array<unsigned, 3> weaponCounts{2, 3, 3};  // legendary, epic, rare
inline constexpr unsigned requiredWeapons = weaponCounts[0] + weaponCounts[1] + weaponCounts[2];
// Four ammo stacks cover half of the eight guaranteed weapons. Optional armor and
// melee drops consume a share of that budget, rather than inflating ammunition.
constexpr unsigned ammoStacks(BonusDrops bonus) {
    const unsigned reductions = static_cast<unsigned>(bonus.armor) + static_cast<unsigned>(bonus.melee);
    return reductions >= requiredWeapons / 2 ? 0 : requiredWeapons / 2 - reductions;
}
}  // namespace lootbeams::midget
