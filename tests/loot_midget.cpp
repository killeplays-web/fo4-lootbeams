#include "lootbeams/loot_midget.hpp"
#include <cstdlib>
using namespace lootbeams::midget;
void check(bool ok) { if (!ok) std::abort(); }
int main() {
    check(weaponCounts[0] == 2);
    check(weaponCounts[1] == 3);
    check(weaponCounts[2] == 3);
    check(requiredWeapons == 8);
    check(ammoStacks({false, false}) == 4);
    check(ammoStacks({true, false}) == 3);
    check(ammoStacks({false, true}) == 3);
    check(ammoStacks({true, true}) == 2);
}
