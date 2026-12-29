#pragma once
#include <array>
#include <unordered_map>
#include <unordered_set>
#include <cstdint>
#include <string>
#include <string_view>
namespace lootbeams::midget {
// A one-off vendor or scripted quest list is not proof of common loot.
// Count distinct lists, never multiple levels of the same list.
struct Distribution {
    std::unordered_map<std::uint32_t,std::uint32_t> first;
    std::unordered_set<std::uint32_t> ordinary;
    void observe(std::uint32_t item, std::uint32_t list, bool injected) {
        if (!item || !list) return;
        if (injected || first.try_emplace(item,list).first->second != list) ordinary.insert(item);
    }
};
inline bool restrictedLabel(std::string_view text) {
    std::string normalized;
    normalized.reserve(text.size());
    for (char c : text) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 'a' - 'A');
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) normalized.push_back(c);
    }
    for (auto marker : {"x02","blackdevil","unique","quest","reward","mechanist","nolegendary",
                        "legendaryitem","legendaryweapon","legendaryarmor","haslegendary","artifact",
                        "prototype","debug","testitem","donotuse","donotplace","cutcontent",
                        "companiononly","bossloot","namedweapon","namedarmor","trophyitem"})
        if (normalized.find(marker) != std::string::npos) return true;
    return false;
}
// Standard, repeatable Fallout4.esm pieces only. Special variants can share
// their models, localized names and ArmorTypePower keyword with common gear.
constexpr bool standardPowerPiece(std::uint32_t id) {
    if (id >= 0x140C4C && id <= 0x140C57) return true; // T-51, Raider
    if (id >= 0x154ABD && id <= 0x154AC8) return true; // T-45, X-01
    for (auto piece : {0x140C3Du,0x140C3Fu,0x140C42u,0x140C45u,0x140C49u,0x140C4Au})
        if (id == piece) return true; // T-60
    return false;
}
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
// Loot container categories, matched on the model path so game language does not matter.
enum class Source : unsigned { dresser, ammo, trash, mailbox, other };
inline constexpr unsigned sourceCount = 5;
struct RobotTemplate {
    std::uint32_t formID;
    std::string_view label;
};
// Base-game robot NPC templates, grouped separately so robot variants are
// selectable without inheriting the larger Gunner NPC pool.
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
// Feral Ghouls are kept unarmed. Other supported humanoid templates can receive a
// randomly selected ranged or melee weapon from the LootBeams catalog.
constexpr bool supportsRandomWeapon(std::string_view label) {
    return label != "Feral Ghoul" && label != "Assaultron" && label != "Major Gutsy";
}
inline Source sourceFor(std::string_view modelPath) {
    std::string path(modelPath);
    for (auto& c : path) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    const auto has = [&](const char* word) { return path.find(word) != std::string::npos; };
    if (has("mailbox") || has("postbox")) return Source::mailbox;
    if (has("trash") || has("garbage") || has("dumpster") || has("wastebasket")) return Source::trash;
    if (has("ammo")) return Source::ammo;
    if (has("dresser") || has("cabinet") || has("desk") || has("wardrobe")) return Source::dresser;
    return Source::other;
}
}  // namespace lootbeams::midget
