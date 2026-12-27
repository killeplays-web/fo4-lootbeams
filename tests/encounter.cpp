#include "lootbeams/encounter.hpp"
#include <cstdlib>
#include <limits>
using namespace lootbeams::encounter;
void expect(bool b) { if (!b) std::abort(); }
int main() {
    expect(checkSpawn(false, true, 1.f, 2.f) == SpawnCheck::wait);
    expect(checkSpawn(true, false, .8f, .8f) == SpawnCheck::wait);
    expect(checkSpawn(true, true, .05f, 2.f) == SpawnCheck::wait);
    expect(checkSpawn(true, true, .11f, 3.f) == SpawnCheck::publish);
    expect(checkSpawn(false, true, 0.f, spawnTimeout) == SpawnCheck::noBody);
    expect(checkSpawn(true, false, 0.f, spawnTimeout) == SpawnCheck::notHostile);
    // A late controller still has a chance to settle before the same 15s deadline.
    SpawnStability model;
    model.sample(true,.2f);
    expect(model.stable == 0.f);
    expect(model.bind(1,2));
    model.sample(true,.2f);
    expect(checkSpawn(true,true,model.stable,13.f) == SpawnCheck::wait);
    expect(model.bind(1,3) && model.stable == 0.f);
    model.sample(true,.05f);
    expect(model.bind(2,3) && model.stable == 0.f);
    model.sample(true,.05f);
    model.sample(false,.05f);
    expect(model.stable == 0.f && !model.bind(2,3));
    model.sample(true,.05f);
    model.sample(true,.05f);
    expect(checkSpawn(true,true,model.stable,13.5f) == SpawnCheck::publish);
    model = {};
    expect(checkSpawn(true,true,model.stable,spawnTimeout) != SpawnCheck::publish);
    Ledger l;
    unsigned calls = 0;
    auto draw = [&](unsigned chance) { ++calls; return chance == 100; };
    expect(!l.prepare(1,0,draw) && !calls);
    expect(l.prepare(1,100,draw) && l.prepare(1,10,draw) && calls == 1);
    expect(!l.prepare(2,1,draw) && !l.prepare(2,100,draw) && calls == 2);
    auto saved = l;
    expect(saved.consume(1,100,draw) && !saved.consume(1,100,draw));
    expect(!saved.consume(2,100,draw) && saved.opened.contains(2) && calls == 2);
    expect(saved.consume(3,100,draw) && calls == 3);
    expect(saved.rolls.empty());
    expect(saved.reset(1) && !saved.reset(1));
    expect(!saved.consume(2,100,draw));  // unrelated source is still consumed
    expect(saved.consume(1,100,draw) && calls == 4);
    expect(l.reset(1) && l.reset(2));    // untouched win and miss
    expect(!l.prepare(1,1,draw) && l.prepare(2,100,draw) && calls == 6);
    auto reload = l;
    expect(!reload.prepare(1,100,draw) && reload.prepare(2,1,draw) && calls == 6);
    Point box{0,0,0}, player{200,0,0};
    auto flat = [](Point,Point){return std::optional<float>(0);};
    auto open = [](Point,Point){return true;};
    auto freeSpot = [](Point){return true;};
    auto p = candidate(box,player,0);
    expect(p.x == 104 && p.y == 0);
    for (unsigned i=0; i<attempts; ++i) {
        float r = range(candidate(box,player,i),box);
        expect(r>=80 && r<=180);
    }
    expect(validate(p,box,player,true,flat,open,freeSpot)->z == 4);
    expect(!validate(p,box,p,true,flat,open,freeSpot));
    expect(!validate(p,box,player,true,flat,open,[](Point){return false;}));
    expect(!validate(p,box,player,true,flat,[](Point,Point){return false;},freeSpot));
    auto gap = [](Point a,Point)->std::optional<float>{if(a.x>130)return {};return 0;};
    expect(!validate(p,box,player,true,gap,open,freeSpot));
    auto ledge = [](Point a,Point)->std::optional<float>{return a.y>20 ? -20.f : 0.f;};
    expect(!validate(p,box,player,true,ledge,open,freeSpot));
    expect(!validate(p,box,{200,0,120},true,flat,open,freeSpot));
    p.x = std::numeric_limits<float>::quiet_NaN();
    expect(!validate(p,box,player,true,flat,open,freeSpot));
    for (unsigned i=0;i<24;++i) {
        expect(finite(spark(i,.4f).offset) && spark(i,.4f).scale > 0);
        expect(spark(i,.8f).scale == 0);
    }
}
