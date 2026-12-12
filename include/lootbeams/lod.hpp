#pragma once
#include "core.hpp"
namespace lootbeams::lod {
enum class Level { full, medium, far };
inline Level choose(float d,float range,int preset,Level previous,bool initialized){
    if(!preset||range<=0)return Level::full;
    float nearEnd=preset==2?.25f:.35f;
    float farStart=preset==2?.48f:.65f;
    if(initialized){
        nearEnd+=previous==Level::full?.035f:-.035f;
        farStart+=previous==Level::far?-.035f:.035f;
    }
    return d<range*nearEnd?Level::full:d<range*farStart?Level::medium:Level::far;
}
inline bool visible(Level level,unsigned layer,bool particles,bool core,bool glow,bool halo){
    if(layer==0)return core;
    if(layer==1)return glow&&(!core||level!=Level::far);
    if(layer==2)return halo&&(level==Level::full||(!core&&!glow));
    return particles&&level==Level::full;
}
inline unsigned interval(Level level){
    return level==Level::full?0:level==Level::medium?66:160;
}
inline float lightRange(float range,int preset){
    return std::min(range,preset==2?600.f:850.f);
}
}
