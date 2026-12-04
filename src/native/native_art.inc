// Opt-in prototype. Engine owns the effect and clone; we retain a reference
// only while tracking it. Never attach/detach its NiNodes manually.
inline std::array<RE::BGSArtObject*,21> artBases{};
inline unsigned artLogs=0;
struct ArtSlot {
    RE::NiPointer<RE::ModelReferenceEffect> effect;
    std::uintptr_t weaponRoot=0;
    RE::TESFormID weaponForm=0;
    unsigned model=0;
    Clock::time_point created{},last{};
    bool ready=false,failed=false;
};
inline std::unordered_map<Key,ArtSlot> arts;
enum class ArtResult { pending, ready, fallback };
inline void finishArt(ArtSlot& a){
    if(a.effect){
        // Native manager performs detach and cleanup on its own update.
        a.effect->finished=true;
        a.effect.reset();
    }
    a.ready=false;
}
inline void clearArts(){
    for(auto& [key,a]:arts)finishArt(a);
    arts.clear();
}
inline void initArts(){
    auto data=RE::TESDataHandler::GetSingleton();if(!data)return;
    unsigned count=0;
    for(unsigned i=0;i<artBases.size();++i){
        artBases[i]=data->LookupForm<RE::BGSArtObject>(0x980+i,"LootBeams.esp");
        if(artBases[i])++count;
    }
    REX::INFO("Native art backend: {} / {} art records",count,artBases.size());
}
inline void sweepSavedArts(){
    // No other mod's effect is touched. Use the manager's locked traversal.
    if(auto lists=RE::ProcessLists::GetSingleton()){
        lists->ForEachModelEffect([](RE::ModelReferenceEffect* e){
            if(e&&e->artObject&&std::find(artBases.begin(),artBases.end(),e->artObject)!=artBases.end())
                e->finished=true;
            return RE::BSContainer::ForEachResult::kContinue;
        });
    }
}
inline void pruneArts(const std::unordered_set<Key>& keep,Clock::time_point now){
    for(auto it=arts.begin();it!=arts.end();){
        auto& a=it->second;
        if(!keep.contains(it->first)&&a.effect)finishArt(a);
        if(!keep.contains(it->first)&&(!a.failed||now-a.last>std::chrono::seconds(30)))it=arts.erase(it);
        else ++it;
    }
}
inline bool artTransformValid(const RE::NiTransform& t){
    return std::isfinite(t.scale)&&std::abs(t.scale)>.001f&&
        std::isfinite(t.translate.x)&&std::isfinite(t.translate.y)&&std::isfinite(t.translate.z);
}
inline ArtResult updateArt(Key key,unsigned tier,RE::TESObjectREFR& item,RE::NiAVObject& weapon,
    RE::NiPoint3 p,float phase,float fade,unsigned& budget){
    const unsigned model=modelIndex(tier);
    if(model>=artBases.size()||!artBases[model])return ArtResult::fallback;
    auto now=Clock::now();auto& a=arts[key];
    const auto identity=reinterpret_cast<std::uintptr_t>(&weapon);
    if(a.weaponRoot!=identity||a.weaponForm!=item.GetFormID()||a.model!=model){
        finishArt(a);a={};a.weaponRoot=identity;a.weaponForm=item.GetFormID();a.model=model;
    }
    a.last=now;
    if(a.failed)return ArtResult::fallback;
    if(a.effect&&a.effect->finished)finishArt(a);
    if(!a.effect){
        if(!budget)return ArtResult::fallback;
        --budget;
        // Pass actual loaded weapon root, never a synthetic scene node.
        // Engine art controller retains its own NiPointer to this root.
        // Finite lifetime limits orphaned effects even if the game saves them.
        auto effect=item.ApplyArtObject(artBases[model],120.f,nullptr,false,false,&weapon,false);
        if(!effect){
            a.failed=true;
            if(artLogs++<80)REX::WARN("Art effect creation rejected {:08X}; using placed fallback",item.GetFormID());
            return ArtResult::fallback;
        }
        a.effect.reset(effect);a.created=now;
        if(artLogs++<80)REX::INFO("Art effect requested {:08X}, model {}, id {}",item.GetFormID(),model,effect->effectID);
    }
    auto root=a.effect->Get3D();
    if(!root||!root->parent||!a.effect->GetAttached()){
        if(now-a.created<std::chrono::milliseconds(1800))return ArtResult::pending;
        finishArt(a);a.failed=true;
        if(artLogs++<80)REX::WARN("Art effect not attached {:08X}; using placed fallback",item.GetFormID());
        return ArtResult::fallback;
    }
    // Never modify the weapon itself or an ancestor if the runtime returns
    // an unexpected node. Confirm this is the effect's own art clone.
    if(root==&weapon||root!=a.effect->artObject3D.get()){
        finishArt(a);a.failed=true;return ArtResult::fallback;
    }
    for(auto parent=weapon.parent;parent;parent=parent->parent)if(parent==root){
        finishArt(a);a.failed=true;return ArtResult::fallback;
    }
    if(!artTransformValid(root->parent->world)){
        finishArt(a);a.failed=true;return ArtResult::fallback;
    }
    RE::NiTransform want{};
    want.rotate.entry[0]={1,0,0,0};want.rotate.entry[1]={0,1,0,0};want.rotate.entry[2]={0,0,1,0};
    want.translate=p;want.scale=(heightPct/75.f)*std::max(.85f,fade);
    root->local=root->parent->world.Invert()*want;
    styleBeam(root,tier,phase,false);
    RE::NiUpdateData update{};update.camera=RE::Main::WorldRootCamera();root->Update(update);
    if(!a.ready){
        a.ready=true;
        bool underWeapon=false;unsigned depth=0;
        for(auto parent=root->parent;parent&&depth++<64;parent=parent->parent)if(parent==&weapon){underWeapon=true;break;}
        if(artLogs++<80)REX::INFO("Art effect ready {:08X}: attached to weapon subtree {}, anchor ({:.2f},{:.2f},{:.2f})",item.GetFormID(),underWeapon,p.x,p.y,p.z);
    }
    return ArtResult::ready;
}
