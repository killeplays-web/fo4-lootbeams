struct LootOptions {
    bool armor=false,ammo=false,valuables=false,onlyLegendary=false,sound=false,shine=false;
    unsigned minimumValue=250;
    std::unordered_set<RE::TESFormID> blocked;
    void load(const settings::Values& values){
        auto on=[&](const char* key){return settings::number(values,key,0,0,1)!=0;};
        armor=on("main:bArmor");ammo=on("main:bAmmo");valuables=on("main:bValuables");
        onlyLegendary=on("main:bLegendaryOnly");sound=on("main:bLegendarySound");
        shine=on("main:bLootShine")&&F4SE::GetPluginInfo("LootShine")!=nullptr;
        minimumValue=settings::number(values,"main:iMinValue",250,10,2000);
        blocked.clear();
        auto it=values.find("main:sblacklist");
        if(it==values.end())return;
        auto data=RE::TESDataHandler::GetSingleton();
        std::istringstream list(it->second);
        for(std::string token;std::getline(list,token,',');){
            auto entry=loot::parse(token);
            if(!entry)continue;
            if(entry->plugin.empty())blocked.insert(entry->id);
            else if(data){
                auto file=data->LookupModByName(entry->plugin);
                if(!file||file->compileIndex==0xFF||(file->compileIndex==0xFE&&entry->id>0xFFF))continue;
                auto id=data->LookupFormID(entry->id,entry->plugin);
                if(id)blocked.insert(id);
            }
        }
    }
    bool supports(RE::TESBoundObject* obj) const {
        if(!obj||blocked.contains(obj->GetFormID()))return false;
        if(obj->As<RE::TESObjectWEAP>())return true;
        if(armor&&obj->As<RE::TESObjectARMO>())return true;
        if(onlyLegendary)return false;
        if(ammo&&obj->As<RE::TESAmmo>())return true;
        if(valuables)if(auto misc=obj->As<RE::TESObjectMISC>())
            return misc->value>=static_cast<int>(minimumValue);
        return false;
    }
} options;
std::optional<Rating> classify(RE::TESBoundObject* obj,const RE::ExtraDataList* extra){
    if(!options.supports(obj))return {};
    if(auto w=obj->As<RE::TESObjectWEAP>()){
        if(!weaponfilter::eligible(*w,extra,false))return {};
        auto& d=weaponfilter::instance(*w,extra);
        auto s=stats(d);
        auto improvementScore=&d!=&w->weaponData?improvement(stats(w->weaponData),s):std::nullopt;
        return rate(calibration.evaluate(category(*w,d),s,improvementScore,legendary(extra)));
    }
    if(auto armor=obj->As<RE::TESObjectARMO>())return loot::byValue(armor->armorData.value,legendary(extra));
    if(auto ammo=obj->As<RE::TESAmmo>())return loot::byValue(std::max(0,ammo->value),false);
    if(auto misc=obj->As<RE::TESObjectMISC>())return loot::byValue(std::max(0,misc->value),false);
    return {};
}
void soundDrop(RE::TESBoundObject* obj,RE::NiPoint3 position){
    auto manager=RE::BSAudioManager::GetSingleton();if(!manager)return;
    RE::BGSSoundDescriptorForm* descriptor=nullptr;
    if(auto w=obj->As<RE::TESObjectWEAP>())descriptor=w->pickupSound;
    if(auto armor=obj->As<RE::TESObjectARMO>())descriptor=armor->pickupSound;
    RE::BSSoundHandle handle{};
    if(descriptor&&manager->GetSoundHandle(handle,descriptor,0.f,0)&&handle.IsValid()){
        handle.SetPosition(position);
        handle.Play();
    }
}
