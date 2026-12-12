#pragma once
#include <cstdint>
#include <string_view>
#include <algorithm>
#include <cctype>
namespace lootbeams::eligibility {
// Verified Fallout 4 WEAPON_FLAGS values. No actor-race restrictions.
inline constexpr std::uint32_t bound=0x2000,cantDrop=0x20000,embedded=0x80000,notPlayable=0x100000;
constexpr bool eligibleFlags(std::uint32_t base,std::uint32_t instance,bool forced){
    const auto flags=base|instance;
    return !(flags&(bound|embedded|notPlayable))&&(!forced||!(flags&cantDrop));
}
inline bool placeholderModel(std::string_view path){
    const auto slash=path.find_last_of("/\\");
    auto name=path.substr(slash==std::string_view::npos?0:slash+1);
    auto equal=[&](std::string_view x){
        return name.size()==x.size()&&std::equal(name.begin(),name.end(),x.begin(),
            [](unsigned char a,unsigned char b){return std::tolower(a)==std::tolower(b);});
    };
    return equal("invisible.nif")||equal("dummy.nif")||equal("null.nif")||equal("empty.nif")||equal("marker.nif");
}
constexpr bool physicalEvidence(bool model,bool equipSlot){return model||equipSlot;}
}
