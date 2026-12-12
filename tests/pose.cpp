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
    // Raw AE memory order: three padded columns, rotation +90deg about Z.
    const Mat raw{{{0,1,0},{-1,0,0},{0,0,1}}};
    auto native=fromColumns(raw,{100,200,300},1);
    check(length(world(native,{40,0,0})-Vec3{100,240,300})<.001f);
    // Previous row interpretation sends the point in the opposite direction.
    check(length(world(Transform{raw,{100,200,300},1},{40,0,0})-Vec3{100,160,300})<.001f);
    check(length(*localPoint(native,{100,240,300})-Vec3{40,0,0})<.001f);
    for(int i=0;i<360;++i){
        float a=i*3.14159265358979323846f/180.f,c=std::cos(a),s=std::sin(a);
        // Native columns for X,Y,Z rotations (not just Z/yaw).
        for(const Mat& cols:std::array<Mat,3>{
            Mat{{{1,0,0},{0,c,s},{0,-s,c}}},
            Mat{{{c,0,-s},{0,1,0},{s,0,c}}},
            Mat{{{c,s,0},{-s,c,0},{0,0,1}}}}){
            auto t=fromColumns(cols,pivot,1.3f);
            auto expected=pivot+(cols[0]*offset.x+cols[1]*offset.y+cols[2]*offset.z)*1.3f;
            auto point=world(t,offset);
            check(length(point-expected)<.003f);
            auto recovered=localPoint(t,point);
            check(recovered&&length(*recovered-offset)<.003f);
            auto local=uprightLocal(t,point,.75f);check(local.has_value());
            auto result=compose(t,fromColumns(toColumns(*local),local->translation,local->scale));
            check(length(result.translation-point)<.003f);
            check(length(world(result,{0,0,100})-(point+Vec3{0,0,75}))<.004f);
            check(length(world(result,{100,0,0})-(point+Vec3{75,0,0}))<.004f);
            auto child=compose(t,native);auto rel=relativeTo(t,child);check(rel.has_value());
            check(length(world(*rel,offset)-world(native,offset))<.004f);
        }
    }
    std::cout<<"Pose tracking and native column storage tests passed\n";
}
