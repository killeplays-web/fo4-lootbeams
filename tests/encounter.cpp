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
    std::vector<Member> members{
        {1,0,10,{0,0,0}}, {2,0,10,{200,0,0}}, {3,1,11,{220,0,0}},
        {4,0,10,{700,0,0}}, {5,0,10,{900,0,0}}
    };
    auto groups = clusterMembers(members,300.f);
    expect(groups.size() == 3);
    expect(groups[0].size() == 2 && groups[1].size() == 1 && groups[2].size() == 2);
    // Grouping is transitive but never crosses encounter-family categories.
    members[3].position = {450,0,0};
    groups = clusterMembers(members,300.f);
    expect(groups.size() == 3 && groups[0].size() == 3);
    members[4].position.x = std::numeric_limits<float>::quiet_NaN();
    groups = clusterMembers(members,300.f);
    expect(groups.size() == 2);
    std::vector<Member> dlcMembers{
        {6,6,100,{0,0,0}}, {7,6,101,{8,0,0}}
    };
    expect(clusterMembers(dlcMembers).size() == 2); // Shared DLC chance, distinct faction families.
    Point box{0,0,0}, player{300,0,0};
    auto flat = [](Point,Point){return std::optional<float>(0);};
    auto open = [](Point,Point){return true;};
    auto freeSpot = [](Point){return true;};
    auto p = candidate(box,player,0);
    expect(p.x == 168 && p.y == 0);
    for (unsigned i=0; i<attempts; ++i) {
        float r = range(candidate(box,player,i),box);
        expect(r>=140 && r<=260);
    }
    expect(validate(p,box,player,true,flat,open,freeSpot)->z == 4);
    expect(!validate(p,box,p,true,flat,open,freeSpot));
    expect(!validate(p,box,player,true,flat,open,[](Point){return false;}));
    expect(!validate(p,box,player,true,flat,[](Point,Point){return false;},freeSpot));
    auto gap = [](Point a,Point)->std::optional<float>{if(a.x>130)return {};return 0;};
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
