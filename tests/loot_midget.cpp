#include "lootbeams/loot_midget.hpp"
#include <cstdlib>
using namespace lootbeams::midget;
void check(bool ok) { if (!ok) std::abort(); }
int main() {
    check(weaponCounts[0] == 2);
    check(weaponCounts[1] == 3);
    check(weaponCounts[2] == 3);
    check(requiredWeapons == 8);
    check(difficultyMultipliers(0).health == 0.75f && difficultyMultipliers(0).damage == 0.75f);
    check(difficultyMultipliers(1).health == 0.90f && difficultyMultipliers(1).damage == 0.85f);
    check(difficultyMultipliers(2).health == 1.00f && difficultyMultipliers(2).damage == 1.00f);
    check(difficultyMultipliers(3).health == 1.25f && difficultyMultipliers(3).damage == 1.15f);
    check(difficultyMultipliers(4).health == 1.50f && difficultyMultipliers(4).damage == 1.30f);
    check(difficultyMultipliers(5).health == 1.75f && difficultyMultipliers(5).damage == 1.50f);
    check(difficultyMultipliers(6).health == 1.75f && difficultyMultipliers(6).damage == 1.50f);
    check(difficultyMultipliers(99).health == 1.00f && difficultyMultipliers(99).damage == 1.00f);
    check(ammoStacks({false, false}) == 4);
    check(ammoStacks({true, false}) == 3);
    check(ammoStacks({false, true}) == 3);
    check(ammoStacks({true, true}) == 2);
}
