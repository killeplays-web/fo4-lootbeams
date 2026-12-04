#include "lootbeams/anchor.hpp"
#include "lootbeams/surface.hpp"
#include <cstdlib>
#include <iostream>
using namespace lootbeams;
using namespace lootbeams::anchoring;
void check(bool x){if(!x){std::cerr<<"anchor check failed\n";std::abort();}}
int main(){
    std::vector<Shape> rifle={{{-24,0,0},24,"Stock","",false},{{0,0,0},12,"Receiver:0","",false},{{42,0,0},42,"BarrelLong","",false},{{0,0,10},6,"Scope","",false}};
    check(choose(rifle)==1);
    rifle[1].name="shape0";rifle[1].parent="Receiver";check(choose(rifle)==1);
    rifle.push_back({{1,2,3},0,"LootBeamAnchor","",true});check(choose(rifle)==4);
    std::vector<Shape> heavy={{{0,0,0},35,"Housing","",false},{{80,0,0},75,"Barrel","",false},{{-20,0,0},25,"AmmoBelt","",false}};check(choose(heavy)==0);
    std::vector<Shape> grenade={{{0,0,0},5,"GrenadeBody","",false},{{0,0,5},1,"Handle","",false}};check(choose(grenade)==0);
    std::vector<Shape> generic={{{0,0,0},15,"Mesh001","",false},{{60,0,0},4,"Mesh002","",false}};check(choose(generic)==0);
    check(!choose(std::vector<Shape>{{{0,0,0},0,"","",false}}));check(!choose(std::vector<Shape>{}));
    check(explicitName("LB_Anchor"));check(!explicitName("ReceiverAnchor"));check(semantic("ReceiverScope")==-.8f);
    auto expected=choose(heavy);
    for(int i=0;i<360;++i){float a=i*3.14159265358979323846f/180.f;auto rotated=heavy;
        for(auto& s:rotated){auto p=s.center;s.center={p.x*std::cos(a)-p.y*std::sin(a)+100,p.x*std::sin(a)+p.y*std::cos(a)-50,p.z+22};}
        check(choose(rotated)==expected);
    }
    std::vector<Vec3> verts{{0,0,0},{10,0,0},{0,10,0},{0,0,0}};
    std::vector<std::uint16_t> ids{0,1,2};
    auto p=surfacePoint(verts,ids,{3,3,5});check(p&&length(*p-Vec3{3,3,0})<.001f);
    p=surfacePoint(verts,ids,{8,8,2});check(p&&length(*p-Vec3{5,5,0})<.001f);
    ids={0,1,9};check(!surfacePoint(verts,ids,{0,0,0}));
    ids={0,3,0};check(!surfacePoint(verts,ids,{0,0,0}));
    check(halfPosition(0x3c00)==1.f&&halfPosition(0xc000)==-2.f&&halfPosition(0x0001)>0.f);
    std::cout<<"Anchor tests passed\n";
}
