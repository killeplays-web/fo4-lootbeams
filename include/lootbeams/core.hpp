#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace lootbeams {
enum class Tier : unsigned { common, uncommon, rare, epic, legendary, special };
struct Color { float r,g,b; };
struct Style { Color color; float height,width,halo,lightRadius,lightStrength; };
// Original tuning, in FO4 game units; not measured BL2 assets.
inline constexpr std::array<Style,6> styles{{
    {{.92f,.94f,1.f},140,2.5f,8,65,.25f},
    {{.20f,1.f,.20f},150,2.6f,9,80,.35f},
    {{.18f,.45f,1.f},160,2.7f,10,95,.45f},
    {{.67f,.24f,1.f},170,2.8f,11,110,.55f},
    {{1.f,.49f,.08f},180,3.0f,12,125,.70f},
    {{.18f,1.f,.86f},180,3.0f,12,140,.80f}
}};
inline float unit(float x) { return std::isfinite(x)?std::clamp(x,0.f,1.f):0.f; }
struct Metrics {
    // Each optional value is a calibrated percentile [0,1] within the weapon's category.
    // The adapter must not convert unknown data into fabricated percentiles.
    std::optional<float> combat, value, functionalMods, secondary;
    bool legendary=false, special=false;
};
struct Rating { Tier tier; float score; float coverage; };
inline Rating rate(const Metrics& m, bool enableSpecial=false) {
    const std::array fields{m.combat,m.value,m.functionalMods,m.secondary};
    constexpr std::array weights{.35f,.25f,.25f,.15f};
    float score=0,coverage=0;
    for (unsigned i=0;i<fields.size();++i) {
        if (fields[i] && std::isfinite(*fields[i])) {
            score+=unit(*fields[i])*weights[i];
            coverage+=weights[i];
        }
    }
    // Missing evidence is neutral, not perfect or worst. Require at least half
    // coverage before awarding epic on ordinary stats alone.
    score+=.5f*(1.f-coverage);
    Tier t=score>=.85f && coverage>=.5f?Tier::epic:
           score>=.65f?Tier::rare:score>=.40f && coverage>0?Tier::uncommon:Tier::common;
    if(m.legendary) t=Tier::legendary;
    if(m.special && enableSpecial) t=Tier::special;
    return {t,unit(score),unit(coverage)};
}
struct Vec3 { float x,y,z; };
inline Vec3 operator+(Vec3 a,Vec3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Vec3 operator-(Vec3 a,Vec3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Vec3 operator*(Vec3 a,float f){return {a.x*f,a.y*f,a.z*f};}
inline bool finite(Vec3 v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
inline float length(Vec3 v){return std::hypot(v.x,v.y,v.z);}
inline Vec3 horizontalUnit(Vec3 v,Vec3 fallback) {
    float l=std::hypot(v.x,v.y);
    return std::isfinite(l)&&l>1e-4f?Vec3{v.x/l,v.y/l,0}:fallback;
}
// Axial billboard: vertical axis remains world Z. At the pole use camera right
// projected onto XY; an additional horizontal halo is needed for top-down viewing.
inline Vec3 beamRight(Vec3 origin,Vec3 eye,Vec3 cameraRight) {
    auto d=eye-origin;
    return horizontalUnit({-d.y,d.x,0},horizontalUnit(cameraRight,{1,0,0}));
}
struct Quad { std::array<Vec3,4> vertices; Vec3 center; float boundRadius; };
inline Quad beamQuad(Vec3 origin,Vec3 eye,Vec3 cameraRight,float height,float halfWidth) {
    height=std::isfinite(height)?std::clamp(height,1.f,1000.f):100.f;
    halfWidth=std::isfinite(halfWidth)?std::clamp(halfWidth,.1f,100.f):3.f;
    Vec3 r=beamRight(origin,eye,cameraRight)*halfWidth;
    Vec3 u{0,0,height};
    return {{origin-r,origin+r,origin+r+u,origin-r+u},origin+u*.5f,
            std::hypot(height*.5f,halfWidth)};
}
inline float distanceFade(float d,float nearEnd,float farEnd) {
    if(!std::isfinite(d)||!std::isfinite(nearEnd)||!std::isfinite(farEnd)||farEnd<=nearEnd) return 0;
    const float t=unit((d-nearEnd)/(farEnd-nearEnd));
    return 1-t*t*(3-2*t);
}
using Key=std::uint64_t; // opaque handle token; adapter must validate its generation.
struct Candidate { Key key; Tier tier; float distance; bool alreadyLit=false,visible=true; };
inline std::vector<Key> select(std::span<const Candidate> items,unsigned limit,float maxDistance,bool lights) {
    std::vector<Candidate> valid;
    if(!std::isfinite(maxDistance)||maxDistance<=0||limit==0) return {};
    limit=std::min(limit,64u);
    for(auto c:items) if(c.key && std::isfinite(c.distance) && c.distance>=0 && c.distance<maxDistance &&
        static_cast<unsigned>(c.tier)<styles.size()) valid.push_back(c);
    auto priority=[&](Candidate c){
        float near=1-c.distance/maxDistance;
        return near*(lights?.70f:.90f)+static_cast<unsigned>(c.tier)/5.f*(lights?.30f:.10f)
               +(lights&&c.alreadyLit?.10f:0.f)-(lights&&!c.visible?.22f:0.f);
    };
    std::sort(valid.begin(),valid.end(),[&](auto a,auto b){
        const auto x=priority(a),y=priority(b);
        return x==y?a.key<b.key:x>y;
    });
    std::vector<Key> result;
    for(auto c:valid) {
        if(std::find(result.begin(),result.end(),c.key)==result.end()) result.push_back(c.key);
        if(result.size()==limit) break;
    }
    return result;
}
}
