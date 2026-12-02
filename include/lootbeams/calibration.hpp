#pragma once
#include "lootbeams/core.hpp"
#include <array>
#include <optional>
namespace lootbeams {
enum class Category : unsigned { pistol, rifle, shotgun, heavy, melee, thrown, other, count };
struct Stats {
    std::optional<float> damage, value, capacity, range, accuracy, speed;
};
inline bool valid(std::optional<float> v) {return v && std::isfinite(*v) && *v>=0;}
class Distribution {
    std::vector<float> values;
public:
    void add(std::optional<float> v) {if(valid(v)) values.push_back(*v);}
    void finish(){std::sort(values.begin(),values.end());}
    std::optional<float> rank(std::optional<float> v) const {
        if(!valid(v)||values.size()<5) return {};
        auto lo=std::lower_bound(values.begin(),values.end(),*v);
        auto hi=std::upper_bound(lo,values.end(),*v);
        return float((lo-values.begin())+(hi-values.begin()))/(2.f*float(values.size()));
    }
};
inline std::optional<float> mean(std::initializer_list<std::optional<float>> inputs){
    float sum=0;unsigned n=0;
    for(auto v:inputs)if(valid(v)){sum+=*v;++n;}
    return n?std::optional<float>(sum/n):std::nullopt;
}
class Calibration {
    struct Group { Distribution damage,value,capacity,range,accuracy,speed;
        void add(const Stats& s){damage.add(s.damage);value.add(s.value);capacity.add(s.capacity);range.add(s.range);accuracy.add(s.accuracy);speed.add(s.speed);}
        void finish(){damage.finish();value.finish();capacity.finish();range.finish();accuracy.finish();speed.finish();}
    };
    std::array<Group,static_cast<unsigned>(Category::count)> groups;
public:
    void add(Category c,const Stats& s){auto i=static_cast<unsigned>(c);if(i<groups.size())groups[i].add(s);}
    void finish(){for(auto& g:groups)g.finish();}
    Metrics evaluate(Category c,const Stats& s,std::optional<float> functional,bool legendary) const {
        auto i=static_cast<unsigned>(c);
        if(i>=groups.size())return {.legendary=legendary};
        auto& g=groups[i];
        return {g.damage.rank(s.damage),g.value.rank(s.value),functional,
            mean({g.capacity.rank(s.capacity),g.range.rank(s.range),g.accuracy.rank(s.accuracy),g.speed.rank(s.speed)}),legendary,false};
    }
};
// Evidence from actual modified stats, not from paint count. Zero means no
// measurable improvement, and unknown means no trustworthy instance data.
inline std::optional<float> improvement(const Stats& base,const Stats& current) {
    float best=0;unsigned n=0;
    auto compare=[&](std::optional<float> a,std::optional<float> b){
        if(valid(a)&&valid(b)&&*a>0){best=std::max(best,unit((*b / *a-1.f)/1.f));++n;}
    };
    compare(base.damage,current.damage);compare(base.capacity,current.capacity);
    compare(base.range,current.range);compare(base.speed,current.speed);
    // Price and cosmetics deliberately do not count as functional improvement.
    return n?std::optional<float>(best):std::nullopt;
}
}
