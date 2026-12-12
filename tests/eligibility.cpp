#include "lootbeams/eligibility.hpp"
#include <cstdlib>
#include <iostream>
using namespace lootbeams::eligibility;
void check(bool ok){if(!ok)std::abort();}
int main(){
    check(eligibleFlags(0,0,true)); // real legendary/modded/creature loot: no race or rarity gate
    check(eligibleFlags(0x8000,0x8000,true)); // automatic
    for(auto f:{bound,embedded,notPlayable}){
        check(!eligibleFlags(f,0,true));check(!eligibleFlags(0,f,true));
        check(!eligibleFlags(f,0,false));check(!eligibleFlags(0,f,false));
    }
    check(!eligibleFlags(cantDrop,0,true));check(!eligibleFlags(0,cantDrop,true));
    check(eligibleFlags(cantDrop,0,false)); // do not hide real already-dropped loot
    check(physicalEvidence(true,false));check(physicalEvidence(false,true));check(!physicalEvidence(false,false));
    check(placeholderModel("Weapons\\Dummy.NIF"));check(placeholderModel("Effects/invisible.nif"));
    check(!placeholderModel("Weapons/LegendaryDummyGun.nif"));check(!placeholderModel("Weapons/AssaultRifle.nif"));
    std::cout<<"Eligibility tests passed\n";
}
