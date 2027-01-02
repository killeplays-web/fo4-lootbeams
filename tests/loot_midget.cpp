#include "lootbeams/loot_midget.hpp"
#include <cstdlib>
using namespace lootbeams::midget;
void check(bool ok) { if (!ok) std::abort(); }
int main() {
    static_assert(nuclearLauncher(0xBD56F,0,false) && nuclearLauncher(0x10E689,0,false));
    static_assert(nuclearLauncher(0x1020304,0xE6B2E,false) && nuclearLauncher(42,0,true));
    static_assert(!nuclearLauncher(0xD1EB0,0,false));
    static_assert(rewardFamily(0x1BBCB5) == rewardFamily(0x1BBCB9));
    static_assert(rewardFamily(0x1BBCBA) == 0x1BBCBA);
    static_assert(rewardFamily(0x101BBCB9) == 0x101BBCB9);
    unsigned eligible = 0;
    for (unsigned roll=0;roll<100;++roll) eligible += powerBudget(roll);
    check(eligible == 10);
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
    Distribution catalog;
    check(!catalog.allows(0x06027414,"DLCNukaWorld.esm",false));
    for (auto id : {0x06027414u,0x06028738u,0x06026BB8u,0x0603B8AAu}) {
        catalog.observe(id,11,false);
        check(catalog.allows(id,"DLCNukaWorld.esm",false));
        check(!catalog.allows(id,"Other.esp",false));
        check(!catalog.allows(id,"DLCNukaWorld.esm",false,0x1234));
    }
    for (auto id : {0x06026BB5u,0x06026BB7u,0x0604A6A1u}) {
        catalog.observe(id,11,false);
        check(!catalog.allows(id,"DLCNukaWorld.esm",false));
    }
    catalog.observe(0x0300F04E,12,false);
    check(catalog.allows(0x0300F04E,"DLCCoast.esm",false));
    catalog.observe(0x787D3,13,false);
    check(catalog.allows(0x787D3,"Fallout4.esm",false));
    for (auto id : {0x0DF42Eu,0x092217u,0x0FE268u,0x0E5881u,0x15B043u,0x03F6F8u}) {
        catalog.observe(id,14,false);
        check(catalog.allows(id,"Fallout4.esm",true));
    }
    catalog.observe(0x24A3A4,15,true);
    check(!catalog.allows(0x24A3A4,"Fallout4.esm",true)); // VR Combat Rifle
    check(catalog.allows(0x0FE268,"Fallout4.esm",true,0x2404C4));
    check(catalog.allows(0x0E5881,"Fallout4.esm",true,0x23A168));
    check(!catalog.allows(0x0DF42E,"Fallout4.esm",true,0x2404C4));
    catalog.observe(0x04025FC4,16,false);
    check(catalog.allows(0x04025FC4,"DLCCoast.esm",true,0x040540AA));
    check(!catalog.allows(0x04025FC4,"DLCCoast.esm",true,0x050540AA));
    catalog.observe(0x03010B81,17,false);
    check(catalog.allows(0x03010B81,"DLCCoast.esm",true,0x03010B85));
    catalog.observe(0x0605221E,18,false);
    check(catalog.allows(0x0605221E,"DLCNukaWorld.esm",true));
    check(!catalog.allows(0x0605221E,"Mod.esp",true));
    catalog.observe(0x0605221E,19,false);
    check(catalog.allows(0x0605221E,"Mod.esp",true));
    check(!catalog.allows(0x0605221E,"ccBGSFO4115-X02.esl",true));
    check(!restrictedKeyword(0x2501B,"dn_HasReceiverRevolver_OBSOLETE"));
    check(!restrictedKeyword(0x2501A,"dn_HasReceiverSingleShot_OBSOLETE"));
    check(restrictedKeyword(0x12501A,"OBSOLETE"));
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
