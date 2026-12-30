#include "lootbeams/menu_color.hpp"
#include <cstdlib>
using namespace lootbeams;
using namespace lootbeams::menucolor;
void check(bool value) { if (!value) std::abort(); }
// Filtered inventory list with a hidden clip, an out-of-date mapping and
// visible items whose entry indices differ from their clip indices.
struct MovieValue {
    enum Kind { invalid, list, array, clip, entry, boolean, number } kind{invalid};
    unsigned id{};
    MovieValue() = default;
    MovieValue(Kind k, unsigned v = 0) : kind(k), id(v) {}
    explicit MovieValue(unsigned v) : kind(number), id(v) {}
    bool IsUInt() const { return kind == number; }
    unsigned GetUInt() const { return id; }
    bool IsInt() const { return false; }
    int GetInt() const { std::abort(); }
    bool IsNumber() const { return false; }
    double GetNumber() const { std::abort(); }
    bool IsObject() const { return kind == list || kind == clip || kind == entry; }
    bool IsBoolean() const { return kind == boolean; }
    bool GetBoolean() const { return id != 0; }
    bool IsArray() const { return kind == array; }
    unsigned GetArraySize() const { return 29; }
    bool GetElement(unsigned i, MovieValue* out) const {
        check(IsArray() && i < GetArraySize());
        *out = {entry,i};
        return true;
    }
    bool GetMember(std::string_view name, MovieValue* out) const {
        if (kind == list && name == "numListItems") *out = {number,5};
        else if (kind == list && name == "entryList") *out = {array};
        else if (kind == clip && name == "visible") *out = {boolean,id != 2};
        else if (kind == clip && name == "itemIndex") {
            constexpr unsigned rows[]{14,7,9,10,0xFFFFFFFFu};
            *out = {number,rows[id]};
        } else if (kind == entry && name == "clipIndex") *out = {number,id == 14 ? 0u : 1u};
        else return false;
        return true;
    }
    std::vector<unsigned> updated;
    bool Invoke(std::string_view name, MovieValue* out, const MovieValue* arg, unsigned count) {
        check(kind == list && count == 1);
        if (name == "GetClipByIndex") {
            check(arg->id < 5);
            *out = {clip,arg->id};
        } else {
            check(name == "UpdateEntry" && arg->kind == entry);
            updated.push_back(arg->id);
        }
        return true;
    }
};
int main() {
    MovieValue inventory(MovieValue::list), missing;
    check(refreshVisible(missing) == 0);
    check(visitVisible(inventory,[](unsigned slot, MovieValue& clip, MovieValue& entry) {
        return slot == clip.id && ((slot == 0 && entry.id == 14) || (slot == 1 && entry.id == 7));
    }) == 2);
    check(inventory.updated.empty());
    check(std::abs(compensate(.08) * .08 - 1.) < .0001);
    check(compensate(1.) == 1. && compensate(0.) == 1. && compensate(.00001) == 64.);
    Index corpse;
    corpse.add("Bayoneted Sniper Rifle",0x2e73ff);
    check(corpse.lookup("(.308) Bayoneted Sniper Rifle") == 0x2e73ff);
    check(refreshVisible(inventory) == 2);
    check(inventory.updated == std::vector<unsigned>{14,7});
    static_assert(rgb(styles[unsigned(Tier::seraph)].color) == 0xFF9AB8);
    static_assert(rgb(styles[unsigned(Tier::pearlescent)].color) == 0x00FFFF);
    // Every tier emitted by beam classification must be convertible to a
    // menu color, including the non-rarity collectible, health and drug tiers.
    auto palette = [](unsigned tier) { return styles[tier].color; };
    for (unsigned tier = 0; tier < styles.size(); ++tier) {
        const std::optional<Rating> rating{
            Rating{static_cast<Tier>(tier), 0.5f, 1.0f}
        };
        const int expected = tier == static_cast<unsigned>(Tier::common)
                                 ? unchanged
                                 : rgb(styles[tier].color);
        check(resolveColor(rating, palette) == expected);
    }
    // The alternate accessible palette's near-white common color is also
    // left to native menu selection styling.
    const auto nearWhite = [](unsigned) { return Color{.949020f, .949020f, .949020f}; };
    const std::optional<Rating> common{
        Rating{Tier::common, 0.5f, 1.0f}
    };
    check(resolveColor(common, nearWhite) == unchanged);
    const auto paleBlue = [](unsigned) { return Color{.80f, .82f, .90f}; };
    check(resolveColor(common, paleBlue) == rgb(paleBlue(0)));
    check(resolveColor(std::optional<Rating>{}, palette) == unchanged);
    // Identical display names across owners are independent. Two conflicting
    // vendor stacks must never pick the first entry or inherit the player color.
    Index player, vendor;
    player.add("Vampire's Garand",0xff9ab8);
    vendor.add("Vampire's Garand",0x00ffff);
    check(vendor.lookup("(.308) Vampire's Garand") == 0x00ffff);
    vendor.add("Vampire's Garand",0xab3dff);
    check(vendor.lookup("Vampire's Garand") == unchanged);
    check(player.lookup("Vampire's Garand") == 0xff9ab8);
    Index index;
    const std::string star = "\xE2\x98\x85";
    check(index.add(star + " Service Rifle", 0xff8000).state == AddState::inserted);
    check(index.lookup("Service Rifle " + star + star) == 0xff8000);
    check(index.lookup("  SERVICE   RIFLE " + star) == 0xff8000);
    check(key("(.45) A Light Shining In Darkness") == key("A Light Shining In Darkness"));
    check(key("(.308) Lucky Garand") == key("Lucky Garand"));
    check(key("(7.62) Explosive Advanced Marksman Rifle") == key("Explosive Advanced Marksman Rifle"));
    check(key("(Shell) Never Ending Advanced Hunting Shotgun") ==
          key("Never Ending Advanced Hunting Shotgun"));
    check(key("(Shell) Explosive Advanced Hunting Shotgun") ==
          key("Explosive Advanced Hunting Shotgun"));
    check(key("(custom) Named Weapon") == "(custom) named weapon");
    Index ammoNames;
    ammoNames.add("Explosive Advanced Marksman Rifle", 0x00ffff);
    check(ammoNames.lookup("(7.62) Explosive Advanced Marksman Rifle") == 0x00ffff);
    ammoNames.add("A Light Shining In Darkness", 0xff8000);
    check(ammoNames.lookup("(.45) A Light Shining In Darkness") == 0xff8000);
    ammoNames.add("Night-Vision Shielded Gauss Rifle", 0xab3dff);
    for (auto ammo : {"2mm", "2mm EC", "2MM EC", "2mmEC", "2mm E.C."})
        check(ammoNames.lookup("(" + std::string(ammo) + ") Night-Vision Shielded Gauss Rifle " + star) == 0xab3dff);
    check(ammoNames.lookup("(custom) Night-Vision Shielded Gauss Rifle") == unchanged);
    ammoNames.add("MC | Tank-top | Military",0xffffff);
    check(ammoNames.lookup("MC | Tank-top | Military") == 0xffffff);
    check(ammoNames.lookup("MC | Tank-top | Urban") == unchanged);
    check(index.lookup("Service Rifle (2)") == unchanged);
    check(index.lookup("Rifle") == unchanged);
    check(index.lookup("Service " + star + " Rifle") == unchanged);
    check(index.add("Service Rifle", 0xff8000).state == AddState::same);
    check(index.lookup("Service Rifle") == 0xff8000);
    auto collision = index.add("service rifle", 0x00ffff);
    check(collision.state == AddState::conflict && collision.previous == 0xff8000);
    check(index.lookup("Service Rifle") == unchanged);
    check(index.add("Custom", unchanged).state == AddState::inserted);
    auto vetoCollision = index.add("Custom", 0x00ffff);
    check(vetoCollision.state == AddState::conflict && vetoCollision.previous == unchanged);
    check(index.lookup("Custom") == unchanged);
    index.add(star, 0x00ffff);
    check(index.lookup("") == unchanged);
    Index chest;
    chest.add("Combat Rifle", 0x33ff33);
    chest.add("Combat Rifle", 0x00ffff);
    chest.addRanked("Combat Rifle", 1, 0x33ff33);
    chest.addRanked("Combat Rifle", 2, 0x00ffff);
    check(chest.lookup("Combat Rifle") == unchanged);
    check(chest.lookup("(.45) Combat Rifle " + star + star) == 0x00ffff);
    check(chest.lookup("Combat Rifle " + star) == 0x33ff33);
    chest.addRanked("Combat Rifle", 2, 0x2e73ff);
    check(chest.lookup("Combat Rifle " + star + star) == unchanged);
    chest.clear();
    check(chest.ranked.empty());
    Index stars;
    check(stars.addItemStars("Legendary Rifle " + star + star, 2).state == AddState::inserted);
    check(stars.lookupStars("Legendary Rifle") == 2);
    check(stars.addItemStars("Legendary Rifle", 2).state == AddState::same);
    check(stars.addItemStars("Legendary Rifle", 1).state == AddState::conflict);
    check(stars.lookupStars("Legendary Rifle") == 0);
    check(stars.addEffectStars("Explosive", 1).state == AddState::inserted);
    check(stars.addEffectStars("Quickdraw", 2).state == AddState::inserted);
    check(stars.lookupStars("Explosive", true) == 1);
    check(stars.lookupStars("Quickdraw", true) == 2);
    stars.clear();
    check(stars.lookupStars("Quickdraw", true) == 0 && stars.entries.empty());
}
