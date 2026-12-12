#pragma once
#include "core.hpp"
#include "settings.hpp"
#include <charconv>
#include <string_view>
namespace lootbeams::loot {
struct Block {std::string plugin;std::uint32_t id;};
inline std::optional<Block> parse(std::string token){
    auto separator=token.find('|');
    auto name=separator==std::string::npos?std::string{}:settings::trim(token.substr(0,separator));
    if(separator!=std::string::npos&&name.empty())return {};
    auto digits=settings::trim(separator==std::string::npos?token:token.substr(separator+1));
    if(digits.starts_with("0x")||digits.starts_with("0X"))digits.erase(0,2);
    if(digits.empty()||digits.size()>8)return {};
    std::uint32_t id=0;
    auto end=digits.data()+digits.size();
    auto r=std::from_chars(digits.data(),end,id,16);
    if(r.ec!=std::errc{}||r.ptr!=end||!id||(!name.empty()&&id>0xFFFFFF))return {};
    return Block{name,id};
}
inline Rating byValue(unsigned value,bool legendary){
    auto tier=legendary?Tier::legendary:value>=1000?Tier::epic:value>=250?Tier::rare:
        value>=50?Tier::uncommon:Tier::common;
    return {tier,unit(value/1000.f),.25f};
}
inline bool allowed(Tier tier,unsigned minimum,bool onlyLegendary){
    return static_cast<unsigned>(tier)>=minimum&&(!onlyLegendary||tier==Tier::legendary);
}
}
