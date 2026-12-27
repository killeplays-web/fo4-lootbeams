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
    check(enemyCategoryCount == 8);
    check(categoryFor("Raider") == 0);
    check(categoryFor("Gunner") == 1);
    check(categoryFor("Brotherhood") == 2);
    check(categoryFor("Synth") == 3);
    check(categoryFor("Super Mutant") == 4);
    check(categoryFor("Feral Ghoul") == 5);
    check(categoryFor("Disciple") == 6);
    check(categoryFor("Operator") == 6);
    check(categoryFor("Pack") == 6);
    check(categoryFor("Rust Devil") == 6);
    check(categoryFor("Children of Atom") == 6);
    check(categoryFor("Forged") == 6);
    check(categoryFor("Assaultron") == 7);
    check(categoryFor("Major Gutsy") == 7);
    check(robotGroup(0x00121D51) == "Assaultron");
    check(robotGroup(0x00121D52) == "Assaultron");
    check(robotGroup(0x000D8418) == "Assaultron");
    check(robotGroup(0x0022CDF7) == "Assaultron");
    check(robotGroup(0x0022CDF8) == "Assaultron");
    check(robotGroup(0x0022CDF9) == "Assaultron");
    check(robotGroup(0x0022CDFA) == "Assaultron");
    check(robotGroup(0x0021DDBE) == "Major Gutsy");
    check(robotGroup(0x00000000).empty());
    check(!supportsRandomWeapon("Feral Ghoul"));
    check(!supportsRandomWeapon("Assaultron"));
    check(!supportsRandomWeapon("Major Gutsy"));
    check(supportsRandomWeapon("Raider"));
    check(supportsRandomWeapon("Gunner"));
    check(supportsRandomWeapon("Synth"));
    check(familyKey("Forged") != familyKey("Disciple"));
    check(familyKey("Disciple") != familyKey("Operator"));
}
