#include "lootbeams/calibration.hpp"
#include <cstdlib>
#include <limits>
using namespace lootbeams;
void check(bool b){if(!b)std::abort();}
int main(){
    Distribution d;
    for(float x:{10,20,30,40,50})d.add(x);
    d.add(std::numeric_limits<float>::quiet_NaN());d.finish();
    check(d.rank(30)==.5f);
    check(d.rank(0)==0.f);check(d.rank(100)==1.f);
    check(!d.rank(-1));check(!d.rank(std::nullopt));
    Calibration c;
    for(float x:{10,20,30,40,50}){
        c.add(Category::pistol,{x,x*10,x,x,x,x});
        c.add(Category::heavy,{x*10,x*100,x,x,x,x});
    }
    c.finish();
    auto p=c.evaluate(Category::pistol,{40,400,40,40,40,40},.6f,false);
    auto h=c.evaluate(Category::heavy,{40,400,40,40,40,40},.6f,false);
    check(p.combat>h.combat);check(p.value>h.value);
    check(!c.evaluate(Category::rifle,{20,20},std::nullopt,false).combat);
    Stats base{20,100,10,100,5,1};
    Stats cosmetic=base;cosmetic.value=200;
    check(improvement(base,cosmetic)==0.f);
    Stats upgrade=base;upgrade.damage=40;
    check(improvement(base,upgrade)==1.f);
    check(!improvement({},{}));
}
