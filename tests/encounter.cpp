#include "lootbeams/encounter.hpp"
#include <cstdlib>
#include <limits>
using namespace lootbeams::encounter;
void expect(bool b) { if (!b) std::abort(); }
int main() {
    expect(friendlyHub(0x2BE8D) && friendlyHub(0x22610) && friendlyHub(0x482C2));
    expect(!friendlyHub(0x24F96) && !friendlyHub(0x5FAA8)); // unclaimed site and cave
    expect(burstDepth(.2f,18.f)==0 && burstDepth(.6f,200.f)>18.f);
    expect(burstDepth(1.f,30.f)==6.f && burstFootprint(.2f)==.6f);
    for (unsigned i=0; i<24; ++i) {
        auto first=spark(i,0);
        expect(std::hypot(first.offset.x,first.offset.y)>22.f && first.scale>=13.f);
        expect(spark(i,.7f).scale>=13.f && spark(i,.95f).scale<first.scale);
        if (i%2) expect(spark(i,.5f).offset.x==first.offset.x);
    }
    expect(std::abs(burstBodyScale(65) - .65f) < .001f);
    expect(burstBodyScale(0) > .19f && burstBodyScale(150) == 1.f);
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
    Ledger carry;
    unsigned draws = 0;
    auto draw = [&](unsigned chance) { ++draws; return chance == 100; };
    expect(carry.start(11,100,draw)==Outcome::won && carry.savedRetry()==1);
    expect(carry.start(12,100,draw)==Outcome::won && draws==2);
    carry.finish(11,false); // No route.
    carry.finish(12,false); // Setup failed too. Only one retry.
    expect(carry.waiting && carry.savedRetry()==1);
    expect(carry.start(11,100,unexpected)==Outcome::ignored);
    expect(carry.start(13,0,unexpected)==Outcome::ignored && carry.waiting);
    carry.rolls[14]=false;
    expect(carry.start(14,5,unexpected)==Outcome::retry && !carry.rolls.contains(14));
    expect(carry.start(14,100,unexpected)==Outcome::ignored && !carry.waiting);
    carry.finish(14,false);
    expect(carry.start(15,100,unexpected)==Outcome::retry);
    expect(carry.savedRetry()==1);
    constexpr ID actor=0xFF000123;
    carry.placed(15,actor);
    expect(carry.savedRetry()==actor);
    Ledger loaded;
    loaded.restoreRetry(carry.savedRetry(),true);
    expect(!loaded.waiting && loaded.retryOwner==actor);
    loaded.finish(actor,false);
    expect(loaded.waiting && loaded.savedRetry()==1);
    loaded.restoreRetry(actor,false);
    expect(loaded.waiting && loaded.retryOwner==0);
    loaded.restoreRetry(1,false);
    expect(loaded.start(16,1,unexpected)==Outcome::retry);
    loaded.placed(16,actor);
    loaded.finish(actor,true);
    expect(!loaded.waiting && loaded.savedRetry()==0);
    expect(loaded.start(17,5,draw)==Outcome::miss && draws==3);
    expect(loaded.start(17,100,unexpected)==Outcome::ignored);
    carry.finish(actor,true);
    expect(carry.start(18,100,draw)==Outcome::won);
    carry.placed(18,actor);
    expect(carry.savedRetry()==0); // A normal PEND actor only resumes, never doubles.
    carry.finish(actor,false); // No visible body.
    expect(carry.start(19,1,unexpected)==Outcome::retry);
    carry.finish(0xFF000234,false); // A separate concurrent failure merges.
    expect(!carry.waiting && carry.retryOwner==19);
    carry.finish(19,true);
    expect(!carry.waiting && carry.savedRetry()==0);
    Point box{0,0,0}, player{300,0,0};
    auto flat = [](Point,Point){return std::optional<float>(0);};
    auto open = [](Point,Point){return true;};
    auto freeSpot = [](Point){return true;};
    auto p = candidate(box,player,0);
    expect(p.x == 96 && p.y == 0);
    for (unsigned i=0; i<attempts; ++i) {
        float r = range(candidate(box,player,i),box);
        expect(r>=95.9f && r<=288.1f);
    }
    expect(validate(p,box,player,flat,open,freeSpot)->z == 4);
    // Reproduce the former live path's behind-wall, lower-floor and range failures.
    auto partition = [](Point a, Point b) { return !(a.x < 170 && b.x > 170); };
    expect(!validate(p,box,player,flat,partition,freeSpot));
    auto drop = [](Point,Point){return std::optional<float>(-180);};
    expect(!validate(p,box,player,drop,open,freeSpot));
    expect(!validate({-96,0,0},box,{550,0,0},flat,open,freeSpot));
    expect(!validate(p,box,{900,0,0},flat,open,freeSpot));
    auto floorAtZero = [](Point a,Point b) -> std::optional<float> {
        if (a.z < 0 || b.z > 0) return {};
        return 0;
    };
    Point wallSafe{0,0,86};
    expect(bool(validate(candidate(wallSafe,player,0),wallSafe,player,floorAtZero,open,freeSpot)));
    expect(!validate(p,box,p,flat,open,freeSpot));
    expect(!validate(p,box,player,flat,open,[](Point){return false;}));
    expect(!validate(p,box,player,flat,[](Point,Point){return false;},freeSpot));
    auto gap = [](Point a,Point)->std::optional<float>{if(a.x>120)return {};return 0;};
    expect(!validate(p,box,player,gap,open,freeSpot));
    auto ledge = [](Point a,Point)->std::optional<float>{return a.y>20 ? -20.f : 0.f;};
    expect(!validate(p,box,player,ledge,open,freeSpot));
    expect(!validate(p,box,{300,0,120},flat,open,freeSpot));
    p.x = std::numeric_limits<float>::quiet_NaN();
    expect(!validate(p,box,player,flat,open,freeSpot));
    for (unsigned i=0;i<24;++i) {
        expect(finite(spark(i,.4f).offset) && spark(i,.4f).scale > 0);
        expect(spark(i,.8f).scale > 0 && spark(i,burstDuration).scale == 0);
    }
    unsigned index=0, frames=0;
    auto last = [](unsigned n)->std::optional<unsigned>{
        return n+1 == attempts ? std::optional<unsigned>{n} : std::nullopt;
    };
    while (index < attempts) {
        const auto start = index;
        auto found=searchBatch(index,last,[]{return false;});
        ++frames;
        expect(index-start<=probesPerFrame && index>start);
        expect(bool(found)==(index==attempts));
    }
    expect(frames==14);
    index=0;
    expect(!searchBatch(index,last,[]{return true;}) && index==1);
    auto early=[](unsigned n)->std::optional<unsigned>{ if(n==3) return n; return {}; };
    expect(searchBatch(index,early,[]{return false;})==3 && index==4);
    Point nearPlayer{95,0,0};
    const auto flank=candidate(box,nearPlayer,0);
    expect(flank.x<0 && range(flank,nearPlayer)>72);
    for(unsigned i=0; i<attempts; ++i) {
        unsigned matches=0;
        for(unsigned j=0; j<attempts; ++j)
            if(range(candidate(box,nearPlayer,i),candidate(box,player,j))<.01f) ++matches;
        expect(matches==1);
    }
    for(Point v : {Point{0,0,0}, Point{0,0,100}, Point{0,0,-20}, Point{17,-90,250}, Point{12,23,0}}) {
        const auto b=billboard(v);
        auto dot=[](Point a,Point c){return a.x*c.x+a.y*c.y+a.z*c.z;};
        for(Point axis : {b.right,b.up,b.toward})
            expect(finite(axis) && std::abs(dot(axis,axis)-1)<.001f);
        expect(std::abs(dot(b.right,b.up))<.001f && std::abs(dot(b.up,b.toward))<.001f);
        expect(std::abs(dot(b.toward,v)-range(v,box))<.001f);
    }
}
