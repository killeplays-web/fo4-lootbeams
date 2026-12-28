#include "lootbeams/menu_color.hpp"
#include <cstdlib>
using namespace lootbeams;
using namespace lootbeams::menucolor;
void check(bool value) { if (!value) std::abort(); }
int main() {
    static_assert(rgb(styles[unsigned(Tier::seraph)].color) == 0xFF9AB8);
    static_assert(rgb(styles[unsigned(Tier::pearlescent)].color) == 0x00FFFF);
    // Every tier emitted by beam classification must be convertible to a
    // menu color, including the non-rarity collectible, health and drug tiers.
    auto palette = [](unsigned tier) { return styles[tier].color; };
    for (unsigned tier = 0; tier < styles.size(); ++tier) {
        const std::optional<Rating> rating{
            Rating{static_cast<Tier>(tier), 0.5f, 1.0f}
        };
        check(resolveColor(rating, palette) == rgb(styles[tier].color));
    }
    check(resolveColor(std::optional<Rating>{}, palette) == unchanged);
    Index index;
    const std::string star = "\xE2\x98\x85";
    check(index.add(star + " Service Rifle", 0xff8000).state == AddState::inserted);
    check(index.lookup("Service Rifle " + star + star) == 0xff8000);
    check(index.lookup("  SERVICE   RIFLE " + star) == 0xff8000);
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
}
