#include "lootbeams/loot_midget.hpp"
#include <cstdlib>
using namespace lootbeams::midget;
void check(bool ok) { if (!ok) std::abort(); }
int main() {
    check(difficultyMultipliers(0).health == 0.75f && difficultyMultipliers(0).damage == 0.75f);
    check(difficultyMultipliers(1).health == 0.90f && difficultyMultipliers(1).damage == 0.85f);
    check(difficultyMultipliers(2).health == 1.00f && difficultyMultipliers(2).damage == 1.00f);
    check(difficultyMultipliers(3).health == 1.25f && difficultyMultipliers(3).damage == 1.15f);
    check(difficultyMultipliers(4).health == 1.50f && difficultyMultipliers(4).damage == 1.30f);
    check(difficultyMultipliers(5).health == 1.75f && difficultyMultipliers(5).damage == 1.50f);
    check(difficultyMultipliers(6).health == 1.75f && difficultyMultipliers(6).damage == 1.50f);
    check(difficultyMultipliers(99).health == 1.00f && difficultyMultipliers(99).damage == 1.00f);
    check(shouldResize(100, 50) && shouldResize(100, 20));
    check(!shouldResize(50, 50) && !shouldResize(85, 100) && !shouldResize(100, 0));
    unsigned hits = 0;
    for (std::uint32_t id = 0xFF000000u; id < 0xFF000000u + 10000; ++id) {
        check(!spawnRoll(id, 0));
        check(spawnRoll(id, 100));
        check(spawnRoll(id, 5) == spawnRoll(id, 5));
        hits += spawnRoll(id, 5);
    }
    check(hits > 400 && hits < 600);
    check(dropCounts[0] == 2 && dropCounts[1] == 3 && dropCounts[2] == 3);
    check(modOdds[0].chance > modOdds[1].chance && modOdds[1].chance > modOdds[2].chance);
    check(modOdds[0].picks > modOdds[1].picks && modOdds[1].picks > modOdds[2].picks);
    check(ammoStackCount == 2);
    check(ammoRange(1).low == 30 && ammoRange(1).high == 60);
    check(ammoRange(100).low == 3 && ammoRange(100).high == 8);
}
