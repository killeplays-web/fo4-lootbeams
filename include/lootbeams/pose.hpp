#pragma once
#include "lootbeams/core.hpp"
namespace lootbeams::pose {
using Mat=std::array<Vec3,3>;
struct Transform {Mat rotation;Vec3 translation;float scale;};
inline constexpr Mat identity{{{1,0,0},{0,1,0},{0,0,1}}};
inline float dot(Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Vec3 cross(Vec3 a,Vec3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline Vec3 multiplyVector(const Mat& m,Vec3 p){return {dot(m[0],p),dot(m[1],p),dot(m[2],p)};}
inline Vec3 world(const Transform& t,Vec3 p){return t.translation+multiplyVector(t.rotation,p)*t.scale;}
inline std::optional<Mat> inverse(const Mat& m){
    auto a=cross(m[1],m[2]),b=cross(m[2],m[0]),c=cross(m[0],m[1]);
    float det=dot(m[0],a);
    if(!std::isfinite(det)||std::abs(det)<.0001f)return {};
    float k=1.f/det;
    Mat out{{{a.x*k,b.x*k,c.x*k},{a.y*k,b.y*k,c.y*k},{a.z*k,b.z*k,c.z*k}}};
    for(auto row:out)if(!finite(row)||length(row)>100.f)return {};
    return out;
}
inline std::optional<Transform> uprightLocal(const Transform& parent,Vec3 anchor,float scale){
    if(!finite(anchor)||!finite(parent.translation)||!std::isfinite(parent.scale)||parent.scale<.001f||parent.scale>1000.f||
       !std::isfinite(scale)||scale<=0.f)return {};
    auto inv=inverse(parent.rotation);if(!inv)return {};
    Transform t{*inv,multiplyVector(*inv,anchor-parent.translation)*(1.f/parent.scale),scale/parent.scale};
    if(!finite(t.translation)||!std::isfinite(t.scale))return {};
    return t;
}
}
