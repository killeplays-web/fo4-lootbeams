#include "lootbeams/loot.hpp"
#include <cstdlib>
using namespace lootbeams;
void check(bool ok){if(!ok)std::abort();}
int main(){
    auto form=loot::parse(" Example.esl | 0x8f0 ");
    check(form&&form->plugin=="Example.esl"&&form->id==0x8f0);
    check(loot::parse("FE012800")->id==0xFE012800);
    for(auto s:{"", "0","|800","x.esp|01000800","x|", "123Z", "xx", "FFFFFFFF1"})check(!loot::parse(s));
    check(loot::byValue(49,false).tier==Tier::common);
    check(loot::byValue(50,false).tier==Tier::uncommon);
    check(loot::byValue(250,false).tier==Tier::rare);
    check(loot::byValue(1000,false).tier==Tier::epic);
    check(loot::byValue(1,true).tier==Tier::legendary);
    check(!loot::allowed(Tier::epic,0,true)&&loot::allowed(Tier::legendary,4,true));
    check(!loot::allowed(Tier::rare,3,false));
}
