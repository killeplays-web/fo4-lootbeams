#pragma once
#include "core.hpp"
#include "settings.hpp"
#include <string_view>

namespace lootbeams::items {
enum class Kind : unsigned { magazine, bobblehead, recipe, other, medicine, food, drug, none };
constexpr Tier beam(Kind k) {
    if (k == Kind::drug) return Tier::drug;
    if (k == Kind::medicine || k == Kind::food) return Tier::health;
    return Tier::collectible;
}

// Fold metadata once per base form. Keep the flags independent of keyword order.
struct Markers {
    bool mag{}, bobble{}, recipe{}, other{}, looseMod{}, stim{}, food{}, ignoreFood{}, chem{};
    void keyword(std::string s) {
        s = settings::lower(std::move(s));
        auto has = [&](std::string_view part) { return s.find(part) != std::string::npos; };
        mag |= has("perkmag") || has("magazinekeyword") || has("objecttypemagazine");
        bobble |= has("bobblehead");
        recipe |= has("recipe") || has("schematic");
        other |= has("collectible") || has("collectable");
        looseMod |= s == "objecttypeloosemod";
        stim |= has("stimpak") || has("stimpack") || has("objecttypemedicine");
        food |= has("objecttypefood") || has("objecttypedrink") || has("objecttypewater") ||
                has("objecttypenukacola") || has("objecttypealcohol") || s == "fruitorvegetable" ||
                s == "slightlyfilling" || s == "hc_sustenancetype_quenchesthirst";
        ignoreFood |= s == "hc_ignoreasfood";
        chem |= has("objecttypechem") || has("objecttypedrug") || has("addictionkeyword") ||
                has("objtype_chembad");
    }
    Kind identify(bool aid, bool book, bool addictive, std::string metadata) const {
        if (looseMod) return Kind::none;
        metadata = settings::lower(std::move(metadata));
        auto has = [&](std::string_view part) { return metadata.find(part) != std::string::npos; };
        if (bobble || has("bobblehead") || has("bobble head")) return Kind::bobblehead;
        if (mag || has("perkmag") || has("grognakcomic") || (book && (has("magazine") || has("comic"))))
            return Kind::magazine;
        if (has("guidebook")) return Kind::other;
        if (recipe || has("recipe") || has("schematic")) return Kind::recipe;
        if (other || has("collectible") || has("collectable") || has("holotapegame") ||
            has("hologram_") || has("trading card")) return Kind::other;
        if (!aid) return Kind::none;
        if (stim || has("stimpak") || has("stimpack") || has("radaway") || has("rad-away") ||
            has("antibiotic") || has("addictol")) return Kind::medicine;
        if (food || (!ignoreFood && (has("foodandfoodware") || has("sweetroll")))) return Kind::food;
        if (chem || addictive) return Kind::drug;
        return Kind::none;
    }
};
} // namespace lootbeams::items
