#include "lootbeams/loot_midget.hpp"
#include <cstdlib>
using namespace lootbeams::midget;
void check(bool ok) { if (!ok) std::abort(); }
int main() {
    static_assert(standardPowerPiece(0x154AC8) && standardPowerPiece(0x140C42));
    static_assert(!standardPowerPiece(0x249854) && !standardPowerPiece(0x24A401));
    static_assert(!standardPowerPiece(0xFE001801) && !standardPowerPiece(0x3E577));
    for (auto name : {"X-02 Helmet", "ccBGSFO4115-X02.esl", "Armor_Power_X_02_Left",
                      "Black Devil", "UniqueRifle", "LL_QuestReward", "HasLegendary_Armor_Luck"})
        check(restrictedLabel(name));
    check(!restrictedLabel("Armor_Power_X01_Helm"));
    check(!restrictedLabel("Service Rifle"));
    for (auto file : {"ccBGSFO4046-TesCan.esl","ccSBJFO4003-Grenade.esl","ccBGSFO4115-X02.esl",
                      "CCOTMFO4001-Remnants.esl","KinggathCreations_FEV.esm"}) {
        check(!sourceAllowsGear(file,0xF99,true));
        check(!sourceAllowsGear(file,0x800,false));
    }
    for (auto form : {0xFD11Bu,0xFA2FBu,0x171B2Bu,0xDC8E7u,0x183FCDu,0xFF995u,0xE942Bu})
        check(!sourceAllowsGear("Fallout4.esm",form,true));
    check(sourceAllowsGear("Fallout4.esm",0x4F46A,true));
    check(sourceAllowsGear("M1Garand.esp",0xF99,true));
    check(!sourceAllowsGear("M1Garand.esp",0xB75E,false));
    check(!sourceAllowsGear("M1Garand.esp",0x638B,true));
    check(!sourceAllowsGear("M1Garand.esp",0x6B41,true));
    check(sourceAllowsGear("F4NVServiceRifleRedux.esp",0x176F,true));
    check(!sourceAllowsGear("F4NVServiceRifleRedux.esp",0x97A5,true));
    check(!sourceAllowsGear("F4NVServiceRifleRedux.esp",0xA878,true));
    check(sourceAllowsGear("CWHuntingShotgun.esp",0xF12,true));
    check(!sourceAllowsGear("DLCCoast.esm",0x4D39B,true));
    check(sourceAllowsGear("DLCCoast.esm",0x2C8B0,true));
    check(!sourceAllowsGear("SnipersOfCommonwealth.esp",0xDD15,true));
    check(sourceAllowsGear("SnipersOfCommonwealth.esp",0x7A20,true));
    check(!sourceAllowsGear("Fallout4.esm",0x0A81AF,false));
    check(!restrictedLabel("ClothesPreWarDress"));
    check(!restrictedLabel("Random_Enemy_Weapons_DLC_NoUniques.esp"));
    check(restrictedLabel("PreWarDress_QuestReward"));
    Distribution pool;
    pool.observe(100,5,false);
    pool.observe(100,5,false);
    check(!pool.ordinary.contains(100));
    pool.observe(100,6,false);
    pool.observe(101,7,true);
    check(pool.ordinary.contains(100) && pool.ordinary.contains(101));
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
    check(sourceFor("SetDressing\\Furniture\\Dresser01.nif") == Source::dresser);
    check(sourceFor("Containers\\AmmoBox01.nif") == Source::ammo);
    check(sourceFor("Containers\\TrashCan01.nif") == Source::trash);
    check(sourceFor("Containers\\MailBox01.nif") == Source::mailbox);
    check(sourceFor("Containers\\Safe01.nif") == Source::other);
    check(sourceFor("") == Source::other);
    check(!supportsRandomWeapon("Feral Ghoul"));
    check(!supportsRandomWeapon("Assaultron"));
    check(!supportsRandomWeapon("Major Gutsy"));
    check(supportsRandomWeapon("Raider"));
    check(supportsRandomWeapon("Gunner"));
    check(supportsRandomWeapon("Brotherhood"));
    check(supportsRandomWeapon("Synth"));
    check(supportsRandomWeapon("Super Mutant"));
    check(supportsRandomWeapon("Disciple"));
    check(supportsRandomWeapon("Gunner"));
    check(robotGroup(0x00121D51) == "Assaultron");
    check(robotGroup(0x00121D52) == "Assaultron");
    check(robotGroup(0x000D8418) == "Assaultron");
    check(robotGroup(0x0022CDF7) == "Assaultron");
    check(robotGroup(0x0022CDF8) == "Assaultron");
    check(robotGroup(0x0022CDF9) == "Assaultron");
    check(robotGroup(0x0022CDFA) == "Assaultron");
    check(robotGroup(0x0021DDBE) == "Major Gutsy");
    check(robotGroup(0x00000000).empty());
}
