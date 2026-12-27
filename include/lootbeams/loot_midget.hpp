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
    raider, gunner, brotherhood, synth, superMutant, feralGhoul, dlc, robots, count
};
inline constexpr unsigned enemyCategoryCount = static_cast<unsigned>(EnemyCategory::count);
inline constexpr std::array<const char*, enemyCategoryCount> enemyCategoryNames{
    "Raider", "Gunner", "Brotherhood", "Synth", "Super Mutant", "Feral Ghoul", "DLC humanoid", "Robots"
};
constexpr unsigned categoryFor(std::string_view label) {
    if (label == "Raider") return static_cast<unsigned>(EnemyCategory::raider);
    if (label == "Gunner") return static_cast<unsigned>(EnemyCategory::gunner);
    if (label == "Brotherhood") return static_cast<unsigned>(EnemyCategory::brotherhood);
    if (label == "Synth") return static_cast<unsigned>(EnemyCategory::synth);
    if (label == "Super Mutant") return static_cast<unsigned>(EnemyCategory::superMutant);
    if (label == "Feral Ghoul") return static_cast<unsigned>(EnemyCategory::feralGhoul);
    if (label == "Assaultron" || label == "Major Gutsy") return static_cast<unsigned>(EnemyCategory::robots);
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

struct RobotTemplate {
    std::uint32_t formID;
    std::string_view label;
};
// Base-game robot NPC templates. They are separate selectable families.
inline constexpr std::array<RobotTemplate, 12> robotTemplates{{
    {0x00121D51, "Assaultron"},
    {0x00121D52, "Assaultron"},
    {0x00179C61, "Assaultron"},
    {0x00179C67, "Assaultron"},
    {0x000D8418, "Assaultron"},
    {0x001C246B, "Assaultron"},
    {0x001CFB13, "Assaultron"},
    {0x0022CDF7, "Assaultron"},
    {0x0022CDF8, "Assaultron"},
    {0x0022CDF9, "Assaultron"},
    {0x0022CDFA, "Assaultron"},
    {0x0021DDBE, "Major Gutsy"},
}};
constexpr std::string_view robotGroup(std::uint32_t formID) {
    for (const auto& robot : robotTemplates) {
        if (robot.formID == formID) return robot.label;
    }
    return {};
}
constexpr bool supportsRandomWeapon(std::string_view label) {
    return label != "Feral Ghoul" && label != "Assaultron" && label != "Major Gutsy";
}
}  // namespace lootbeams::midget
