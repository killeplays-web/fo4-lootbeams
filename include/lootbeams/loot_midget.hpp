#pragma once
#include <array>
#include <cstdint>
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
// Deterministic 0-99 bucket from the actor's reference ID (splitmix64 mix).
constexpr bool spawnRoll(std::uint32_t refID, unsigned chance) {
    std::uint64_t x = refID + 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    x ^= x >> 31;
    return x % 100 < chance;
}
}  // namespace lootbeams::midget
