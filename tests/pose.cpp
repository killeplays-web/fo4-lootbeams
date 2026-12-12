#include "lootbeams/pose.hpp"
#include <cstdlib>
#include <iostream>
using namespace lootbeams;
using namespace lootbeams::pose;
void check(bool ok){if(!ok)std::abort();}
int main(){
    const Vec3 pivot{120,-80,20},offset{65,12,7};
    for(int i=0;i<360;++i){
        float a=i*3.14159265358979323846f/180.f,c=std::cos(a),s=std::sin(a);
        Transform weapon{{{{c,-s,0},{s,c,0},{0,0,1}}},pivot,1.f};
        auto p=world(weapon,offset);
        check(length(p-Vec3{pivot.x+c*offset.x-s*offset.y,pivot.y+s*offset.x+c*offset.y,pivot.z+offset.z})<.001f);
        Transform parent{{{{0,-1.25f,0},{.8f,0,0},{0,0,1}}},{10,22,3},1.5f};
        auto local=uprightLocal(parent,p,.75f);
        check(local.has_value());
        check(length(world(parent,local->translation)-p)<.002f);
        check(length(world(parent,world(*local,{0,0,100}))-(p+Vec3{0,0,75}))<.003f);
    }
    Transform broken{{{{1,0,0},{1,0,0},{1,0,0}}},{0,0,0},1};
    check(!uprightLocal(broken,{1,2,3},1));
    Transform ok{identity,{0,0,0},0};
    check(!uprightLocal(ok,{1,2,3},1));
    std::cout<<"Pose tracking tests passed\n";
}
