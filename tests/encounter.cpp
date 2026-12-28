#include "lootbeams/encounter.hpp"
#include <cstdlib>
#include <limits>
using namespace lootbeams::encounter;
void expect(bool b) { if (!b) std::abort(); }
int main() {
    TestRollQueue testRolls;
    expect(testRolls.chance(0) == 0 && !testRolls.pending());
    expect(testRolls.enqueue() && testRolls.enqueue());
    expect(testRolls.pending() && testRolls.chance(0) == 100 && testRolls.chance(35) == 100);
    expect(testRolls.consume() && testRolls.pending() && testRolls.count == 1);
    expect(testRolls.consume() && !testRolls.pending() && testRolls.chance(35) == 35);
    for (unsigned i = 0; i < 8; ++i) expect(testRolls.enqueue());
    expect(!testRolls.enqueue(8) && testRolls.count == 8);
    testRolls.clear();
    expect(!testRolls.pending() && testRolls.chance(0) == 0);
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
    expect(!hudOpened(0,0) && hudOpened(0,4) && !hudOpened(4,4));
    expect(hudOpened(4,5) && !hudOpened(4,0));
    expect(!eligible(Trigger::quickLoot,true,true));
    expect(!eligible(Trigger::lockChanged,true,true));
    expect(!eligible(Trigger::lockChanged,false,false));
    expect(eligible(Trigger::quickLoot,false,false));
    expect(eligible(Trigger::lockChanged,false,true));
    for (bool win : {true,false}) {
        Ledger used;
        unsigned calls = 0;
        auto draw = [&](unsigned) { ++calls; return win; };
        auto fire = [&](Trigger trigger, bool locked) {
            return eligible(trigger, locked, true) && used.consume(42, 50, draw);
        };
        expect(!fire(Trigger::quickLoot,true) && !fire(Trigger::lockChanged,true));
        expect(!used.consume(42,0,draw) && !calls);
        expect(fire(Trigger::lockChanged,false) == win);
        expect(!fire(Trigger::quickLoot,false) && !fire(Trigger::lockChanged,false) && calls == 1);
        auto restored = used;
        expect(!restored.consume(42,100,draw) && calls == 1);
        expect(used.reset(42));
        expect(fire(Trigger::quickLoot,false) == win);
        expect(!fire(Trigger::lockChanged,false) && calls == 2);
        expect(used.consume(43,100,draw) == win && calls == 3);
    }
    Ledger legacy;
    legacy.rolls = {{10,true},{11,false}};
    auto unexpected = [](unsigned) { std::abort(); return false; };
    expect(legacy.consume(10,5,unexpected) && !legacy.consume(11,5,unexpected));
    Point box{0,0,0}, player{300,0,0};
    auto flat = [](Point,Point){return std::optional<float>(0);};
    auto open = [](Point,Point){return true;};
    auto freeSpot = [](Point){return true;};
    auto p = candidate(box,player,0);
    expect(p.x == 104 && p.y == 0);
    for (unsigned i=0; i<attempts; ++i) {
        float r = range(candidate(box,player,i),box);
        expect(r>=100 && r<=165);
    }
    expect(validate(p,box,player,true,flat,open,freeSpot)->z == 4);
    // Test spawns retain floor/footprint clearance but may omit the route-to-player
    // check; this is useful for testing in cramped rooms around cluttered containers.
    expect(!validate(p,box,{900,0,0},true,flat,open,freeSpot));
    expect(bool(validate(p,box,{900,0,0},false,flat,open,freeSpot)));
    auto floorAtZero = [](Point a,Point b) -> std::optional<float> {
        if (a.z < 0 || b.z > 0) return {};
        return 0;
    };
    Point wallSafe{0,0,86};
    expect(bool(validate(candidate(wallSafe,player,0),wallSafe,player,true,floorAtZero,open,freeSpot)));
    expect(!validate(p,box,p,true,flat,open,freeSpot));
    expect(!validate(p,box,player,true,flat,open,[](Point){return false;}));
    expect(!validate(p,box,player,true,flat,[](Point,Point){return false;},freeSpot));
    auto gap = [](Point a,Point)->std::optional<float>{if(a.x>120)return {};return 0;};
    expect(!validate(p,box,player,true,gap,open,freeSpot));
    auto ledge = [](Point a,Point)->std::optional<float>{return a.y>20 ? -20.f : 0.f;};
    expect(!validate(p,box,player,true,ledge,open,freeSpot));
    expect(!validate(p,box,{300,0,120},true,flat,open,freeSpot));
    p.x = std::numeric_limits<float>::quiet_NaN();
    expect(!validate(p,box,player,true,flat,open,freeSpot));
    for (unsigned i=0;i<24;++i) {
        expect(finite(spark(i,.4f).offset) && spark(i,.4f).scale > 0);
        expect(spark(i,.8f).scale == 0);
    }
}
