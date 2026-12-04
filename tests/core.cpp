#include "lootbeams/core.hpp"
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace lootbeams;
void check(bool b) { if(!b) { std::cerr<<"check failed\n"; std::abort(); } }
int main(){
    check(rate({}).tier==Tier::common);
    check(rate({0.f,0.f,0.f,0.f}).tier==Tier::common);
    check(rate({1.f,1.f,1.f,1.f}).tier==Tier::epic);
    check(rate({1.f,std::nullopt,std::nullopt,std::nullopt}).tier!=Tier::epic);
    check(rate({.legendary=true}).tier==Tier::legendary);
    check(rate({.special=true},true).tier==Tier::special);
    check(rate({.special=true}).tier==Tier::common);
    auto nan=std::numeric_limits<float>::quiet_NaN();
    check(rate({nan}).coverage==0);
    for(auto eye:std::array<Vec3,4>{{{1,0,1},{0,1,1},{0,0,10},{0,0,0}}}) {
        auto q=beamQuad({0,0,0},eye,{1,0,0},100,4);
        for(auto v:q.vertices) check(finite(v)&&length(v-q.center)<=q.boundRadius+.001f);
        check(q.vertices[2].z==100);
        auto r=beamRight({0,0,0},eye,{1,0,0});
        check(std::abs(length(r)-1)<.001f);
        check(std::abs(r.x*eye.x+r.y*eye.y)<.001f);
    }
    check(distanceFade(0,100,200)==1);
    check(distanceFade(150,100,200)==.5f);
    check(distanceFade(200,100,200)==0);
    check(distanceFade(nan,100,200)==0);
    std::array<Candidate,6> c{{{1,Tier::common,10},{2,Tier::legendary,10},{2,Tier::rare,11},{3,Tier::rare,nan},{4,Tier::rare,1000},{5,Tier::rare,20}}};
    auto a=select(c,99,100,true);
    check(a.size()==3 && a[0]==2);
    check(select(c,0,100,true).empty());
    std::vector<Candidate> many;
    for(unsigned i=1;i<=100;++i) many.push_back({i,Tier::common,1});
    check(select(many,4,100,true).size()==4);
    check(select(many,32,100,true).size()==32);
    check(select(many,64,100,true).size()==64);
    check(select(many,100,100,true).size()==64);
    check(select(many,100,100,false).size()==64);
    std::cout<<"Core tests passed\n";
}
