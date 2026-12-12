#pragma once
#include <RE/Fallout.h>
#include "lootbeams/eligibility.hpp"
namespace lootbeams::weaponfilter {
inline const RE::TESObjectWEAP::InstanceData& instance(RE::TESObjectWEAP& w,const RE::ExtraDataList* extra){
    if(extra)if(auto i=extra->GetByType<RE::ExtraInstanceData>();i&&i->base==&w&&i->data)
        return *static_cast<const RE::TESObjectWEAP::InstanceData*>(i->data.get());
    return w.weaponData;
}
inline bool eligible(RE::TESObjectWEAP& w,const RE::ExtraDataList* extra,bool forced){
    const auto& d=instance(w,extra);
    if(!eligibility::eligibleFlags(static_cast<std::uint32_t>(w.weaponData.flags.get()),
       static_cast<std::uint32_t>(d.flags.get()),forced))return false;
    // A template can provide the model; instance mods can supply the geometry.
    // Do not reject otherwise playable modded weapons merely for lacking a
    // base-model path if they have a real equip slot.
    bool model=false,placeholder=false;
    auto current=&w;
    for(unsigned depth=0;current&&depth<8;++depth){
        const auto path=current->GetModel();
        if(path&&*path){
            if(eligibility::placeholderModel(path))placeholder=true;
            else model=true;
            break;
        }
        auto next=current->weaponTemplate;
        if(next==current)break;
        current=next;
    }
    if(placeholder)return false;
    return eligibility::physicalEvidence(model,d.equipSlot!=nullptr);
}
}
