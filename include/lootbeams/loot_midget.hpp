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
    bool allows(std::uint32_t item, std::string_view file, bool weapon, std::uint32_t effect = 0) const;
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
    // PreWarDress and NoUniques contain accidental keyword substrings.
    for (auto exception : {"prewardress","nouniques"}) {
        auto at = normalized.find(exception);
        if (at != std::string::npos) normalized.erase(at,std::string_view(exception).size());
    }
    for (auto marker : {"x02","blackdevil","unique","quest","reward","mechanist","nolegendary",
                        "legendaryitem","legendaryweapon","legendaryarmor","haslegendary","artifact",
                        "prototype","debug","testitem","donotuse","donotplace","cutcontent",
                        "companiononly","bossloot","namedweapon","namedarmor","trophyitem",
                        "silvershroud","grognak","kellogg","maxsoncoat","weddingring","nukagirl",
                        "weapononback","weaponsontheback","obsolete","nonplayable","devgun","secretweapon","alienblaster","broadsider","cryolator",
                        "junkjet","shishkebab","deliverer","teslacannon","heavyincinerator",
                        "ccdmifo4","ccbgsfo4","ccsbjfo4","ccfsvfo4","ccotmfo4","bgsfo4047"})
        if (normalized.find(marker) != std::string::npos) return true;
    return false;
}
// These are ordinary pieces with dedicated distribution lists. Avoid basing
// exceptions on localized names, editor ID availability or arbitrary ID ranges.
inline bool singleListArmor(std::string_view src, std::uint32_t id) {
    if (src == "dlcnukaworld.esm") {
        constexpr std::uint32_t pieces[]{
            // Pack
            0x2741E,0x2741C,0x2741A,0x27417,0x27415,0x27414,0x27412,0x27410,0x2740D,0x2740B,
            // Operators
            0x3B8AE,0x3B8AB,0x3B8AA,0x28743,0x28741,0x2873F,0x2873B,0x28739,0x28738,
            0x28737,0x28736,0x28735,0x28734,0x28733,0x28732,0x28731,0x28730,
            // Disciples
            0x3B559,0x3B558,0x3B557,0x3B556,0x3B555,0x3B554,0x26BC1,0x26BC0,0x26BBF,0x26BBE,
            0x26BBC,0x26BBB,0x26BBA,0x26BB9,0x26BB8,0x26BB4,0x26BB2,0x26BAF,0x26BAD,0x26BAB};
        for (auto piece : pieces) if (piece == id) return true;
    }
    if (src == "dlccoast.esm") { // Trapper and Marine
        for (auto piece : {0xF04Eu,0xF04Du,0xF04Cu,0xF04Bu,0xF04Au,0xEE79u,0xEE78u,0xEE77u,
                           0xEE76u,0xEE75u,0x540FCu,0x4FA89u,0x4FA88u,0x4E698u,0x9E58u})
            if (piece == id) return true;
    }
    if (src == "dlcrobot.esm") { // Robot armor
        for (auto piece : {0x863Fu,0x8644u,0x8648u,0x8642u,0x8646u,0x864Au,0x864Cu,0x864Eu})
            if (piece == id) return true;
    }
    if (src == "fallout4.esm") { // Metal, Railroad, guard, security and Brotherhood gear
        for (auto piece : {0x787D3u,0x1BBCB9u,0x1BBCB8u,0x1BBCB7u,0x1BBCB6u,0x1BBCB5u,0xAF0EEu,
                           0x156C0Du,0x154F10u,0x821B6u,0x821B4u,0x169523u,0xE4501u,0xE44FFu,
                           0xE370Eu,0xE1AF6u,0xE1A39u,0xDEDE9u,0xDEDE7u})
            if (piece == id) return true;
    }
    return false;
}
inline std::string sourceName(std::string_view file) {
    std::string src(file);
    for (char& c : src) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 'a' - 'A');
    return src;
}
// Source file, not winning override. Local IDs keep these rules independent
// of load order. CC gear, including repeatable CC variants, stays out of rolls.
inline bool sourceAllowsGear(std::string_view file, std::uint32_t id, bool weapon, bool singleList = false) {
    const auto src = sourceName(file);
    if (src.empty() || (src.starts_with("cc") && src.find("fo4") != src.npos) ||
        src.starts_with("kinggathcreations_") || src == "llamacompanionheatherv2.esp" ||
        src == "companionivy.esm" || src == "settlementvisitors2.esm") return false;
    if (!weapon) {
        if (singleList && !singleListArmor(src,id)) return false;
        // Companion clothing can share a display name with common loot.
        if (src == "fallout4.esm") {
            constexpr std::uint32_t personal[]{
                0x13AEF5,0x237679,0x1E8CAB,0x1921D8,0x01F17B,0x1921D6,0x0E2E2C,0x237685,
                0x1153D9,0x1F1A7F,0x237677,0x04A51F,0x237688,0x0316D4,0x237683,0x237682,
                0x0A81AF,0x116806,0x09F252,0x0A81B0,0x22F0DD,0x116808,0x237686,0x10C3CA,
                0x237678,0x237680,0x0E2E2E};
            for (auto piece : personal) if (id == piece) return false;
        }
        if (src == "dlccoast.esm") {
            for (auto piece : {0x022601u,0x048234u,0x0391E8u,0x0391E6u,0x046027u,0x0247C5u,0x0305BEu,0x0247C8u})
                if (id == piece) return false;
        }
        return src != "m1garand.esp" && src != "f4nvservicerifleredux.esp" && src != "alyxmod.esp";
    }
    if (src == "fallout4.esm") {
        // Ordinary weapon bases only. Dedicated LL variants can make a
        // one-off weapon like the Broadsider pass a list frequency test.
        constexpr std::uint32_t bases[]{
            0x185D25,0x16498F,0x1633CC,0x15B043,0x14D09E,0x14831C,0x14831B,0x14831A,
            0x147BE4,0x143AB5,0x142FAB,0x11B336,0x100AE9,0x0FF964,0x0FE268,0x0E7AB9,
            0x0E27BC,0x0D8576,0x0D83BF,0x0FDC81,0x0FDC7D,0x0FC9C3,0x0FA3E8,0x0FA2F6,
            0x0E5881,0x0DF42E,0x0DDB7C,0x0D1EB0,0x0CE97D,0x0BD56F,0x09983B,0x05C250,
            0x05524B,0x092217,0x0913CA,0x08E736,0x08C14D,0x04F46A,0x03F6F8,0x01DACF,
            0x004822,0x00463F,0x01F669,0x024F55,0x033FE0};
        for (auto base : bases) if (base == id) return true;
        return false;
    }
    if (src == "dlcrobot.esm") return id == 0x20F8 || id == 0x8B8E;
    if (src == "dlccoast.esm") return id == 0x4B5F4 || id == 0x2C8B0 || id == 0x25FC4 ||
                                      id == 0x10B81 || id == 0x9582;
    if (src == "dlcnukaworld.esm") return id == 0x415B3 || id == 0x33B60 || id == 0x1AABC ||
                                          id == 0x5221E || id == 0x52215 || id == 0x46A29 || id == 0x396A7;
    if (singleList || src.starts_with("dlcworkshop")) return false;
    if (src == "snipersofcommonwealth.esp")
        return id == 0x1125B || id == 0x7A20 || id == 0xF9A || id == 0x895B || id == 0x7A24 || id == 0x6AE8;
    if (src == "f4nvservicerifleredux.esp") return id == 0x176F || id == 0x1857 || id == 0x185D;
    if (src == "m1garand.esp") return id == 0xF99 || id == 0x1745;
    if (src == "csepdetour.esp" || src == "nukaworldstory.esp" || src == "slugwashsewer.esp" ||
        src == "critters.esp" || src == "ilbtest.esp") return false;
    return true;
}
inline bool Distribution::allows(std::uint32_t item, std::string_view file, bool weapon, std::uint32_t effect) const {
    const bool singleList = !ordinary.contains(item);
    if (singleList && !first.contains(item)) return false;
    const auto local = item & ((item >> 24) == 0xFE ? 0xFFFu : 0xFFFFFFu);
    if (!sourceAllowsGear(file,local,weapon,singleList)) return false;
    if (!effect) return true;
    // The stock fire, radiation and stagger effects are intrinsic to these
    // weapons. Match both records, including the load slot, to reject overrides
    // that replace the stock effect with a different enchantment.
    if (!weapon || (item >> 24) != (effect >> 24)) return false;
    if (item == 0x0FE268) return effect == 0x2404C4;
    if (item == 0x0E5881) return effect == 0x23A168;
    return sourceName(file) == "dlccoast.esm" && ((local == 0x25FC4 && (effect & 0xFFFFFFu) == 0x540AA) ||
                                     (local == 0x10B81 && (effect & 0xFFFFFFu) == 0x10B85));
}
inline bool restrictedKeyword(std::uint32_t id, std::string_view label) {
    // Two obsolete receiver naming hints are still on playable pipe guns.
    return id != 0x2501A && id != 0x2501B && restrictedLabel(label);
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
// These IDs are fixed Fallout4.esm forms. Reject launcher families only on
// the actor side, including derived weapons that share the ammo or keyword.
constexpr bool nuclearLauncher(std::uint32_t weapon, std::uint32_t ammo, bool fatManKeyword) {
    return weapon == 0xBD56F || weapon == 0x10E689 || ammo == 0xE6B2E || fatManKeyword;
}
// Roll once per pack, not per retry or limb. An eligible pack still has to
// choose armor and win a slot in the appropriate armor pool.
constexpr bool powerBudget(unsigned roll) { return roll < 10; }
// Armor_Railroad01 through Armor_Railroad05 are five grades of one coat.
constexpr std::uint32_t rewardFamily(std::uint32_t form) {
    return form >= 0x1BBCB5 && form <= 0x1BBCB9 ? 0x1BBCB5 : form;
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
