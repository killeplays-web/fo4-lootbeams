#include "lootbeams/menu_color.hpp"
#include <cstdlib>
using namespace lootbeams;
using namespace lootbeams::menucolor;
void check(bool value) { if (!value) std::abort(); }
int main() {
    static_assert(rgb(styles[unsigned(Tier::seraph)].color) == 0xFF9AB8);
    static_assert(rgb(styles[unsigned(Tier::pearlescent)].color) == 0x00FFFF);
    Index index;
    const std::string star = "\xE2\x98\x85";
    index.add(star + " Service Rifle", 0xff8000);
    check(index.lookup("Service Rifle " + star + star) == 0xff8000);
    check(index.lookup("  SERVICE   RIFLE " + star) == 0xff8000);
    check(index.lookup("Service Rifle (2)") == unchanged);
    check(index.lookup("Rifle") == unchanged);
    check(index.lookup("Service " + star + " Rifle") == unchanged);
    index.add("Service Rifle", 0xff8000);
    check(index.lookup("Service Rifle") == 0xff8000);
    index.add("service rifle", 0x00ffff);
    check(index.lookup("Service Rifle") == unchanged);
    index.add("Custom", unchanged);
    index.add("Custom", 0x00ffff);
    check(index.lookup("Custom") == unchanged);
    index.add(star, 0x00ffff);
    check(index.lookup("") == unchanged);
}
