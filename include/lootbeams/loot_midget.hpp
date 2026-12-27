#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
namespace lootbeams::midget {
inline constexpr std::array<unsigned, 3> dropCounts{2, 3, 3};  // legendary, epic, rare
// Per mod slot: chance of a random mod, and how many candidates compete (best value wins).
struct ModOdds {
    unsigned chance;
    unsigned picks;
};
inline constexpr std::array<ModOdds, 3> modOdds{{{85, 3}, {60, 2}, {35, 1}}};  // legendary, epic, rare
inline constexpr unsigned ammoStackCount = 2;
struct Range {
    unsigned low;
    unsigned high;
};
// Expensive rounds (rockets, mini nukes and the like) come in small stacks.
constexpr Range ammoRange(int value) { return value >= 20 ? Range{3, 8} : Range{30, 60}; }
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
// 100% is a diagnostic bypass, preserving custom actor scale.
constexpr bool shouldResize(unsigned current, unsigned requested) {
    return requested >= 20 && requested < 100 && current != requested;
}
// Encounter chance is shared by all templates in a faction/race family.
enum class EnemyCategory : unsigned {
    raider, gunner, brotherhood, synth, superMutant, feralGhoul, dlc, count
};
inline constexpr unsigned enemyCategoryCount = static_cast<unsigned>(EnemyCategory::count);
inline constexpr std::array<const char*, enemyCategoryCount> enemyCategoryNames{
    "Raider", "Gunner", "Brotherhood", "Synth", "Super Mutant", "Feral Ghoul", "DLC humanoid"
};
constexpr unsigned categoryFor(std::string_view label) {
    if (label == "Raider") return static_cast<unsigned>(EnemyCategory::raider);
    if (label == "Gunner") return static_cast<unsigned>(EnemyCategory::gunner);
    if (label == "Brotherhood") return static_cast<unsigned>(EnemyCategory::brotherhood);
    if (label == "Synth") return static_cast<unsigned>(EnemyCategory::synth);
    if (label == "Super Mutant") return static_cast<unsigned>(EnemyCategory::superMutant);
    if (label == "Feral Ghoul") return static_cast<unsigned>(EnemyCategory::feralGhoul);
    return static_cast<unsigned>(EnemyCategory::dlc);
}
constexpr std::uint32_t familyKey(std::string_view label) {
    // FNV-1a key groups one exact faction/race family while the MCM chance
    // category may intentionally be shared (e.g. all DLC humanoids).
    std::uint32_t hash = 2166136261u;
    for (unsigned char ch : label) {
        hash ^= ch;
        hash *= 16777619u;
    }
    return hash;
}
}  // namespace lootbeams::midget
