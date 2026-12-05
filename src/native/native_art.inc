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
    RE::NiPoint3 anchorLocal{};
    float visualScale=1.f;
    bool ready=false,failed=false,anchorValid=false,hookLogged=false;
};
inline std::unordered_map<Key,ArtSlot> arts;
enum class ArtResult { pending, ready, fallback };
// Exact 1.11.240 executable: primary ModelReferenceEffect vtable ID 833957,
// Get3D slot 0x2C -> 2226486, UpdatePosition 0x40 -> 2226489,
// GetAttached 0x42 -> 2226495. Verify before touching an engine vtable.
// Header comments are not ABI contracts (several are shifted).
using ArtPositionFn=void(*)(RE::ModelReferenceEffect*);
inline ArtPositionFn originalArtPosition=nullptr;
inline std::uintptr_t artVtable=0;
inline bool artABI=false,artHookInstalled=false;
inline thread_local bool artTaskThread=false;
inline std::atomic_uint artHookHits{0},artOtherThreadHits{0};
inline bool isArtEffect(const RE::BSTempEffect* effect){
    return effect&&artABI&&*reinterpret_cast<const std::uintptr_t*>(effect)==artVtable;
}
inline RE::NiAVObject* art3D(RE::ModelReferenceEffect* effect){
    if(!isArtEffect(effect))return nullptr;
    // Exact getter verified in the executable (mov rax,[rcx+0xC8]; ret).
    using Fn=RE::NiAVObject*(*)(RE::ModelReferenceEffect*);
    static REL::Relocation<Fn> fn{REL::ID(2226486)};
    return fn(effect);
}
inline bool artAttached(RE::ModelReferenceEffect* effect){
    if(!isArtEffect(effect))return false;
    using Fn=bool(*)(RE::ModelReferenceEffect*);
    static REL::Relocation<Fn> fn{REL::ID(2226495)};
    return fn(effect);
}
inline RE::BGSArtObject* artForm(RE::ModelReferenceEffect* effect){
    if(!isArtEffect(effect))return nullptr;
    RE::BGSArtObject* result=nullptr;
    std::memcpy(&result,reinterpret_cast<const std::byte*>(effect)+0xB8,sizeof(result));
    return result;
}
inline bool isOwnedArtRoot(RE::NiAVObject* object){
    for(auto& [key,a]:arts)if(a.effect&&art3D(a.effect.get())==object)return true;
    return false;
}
inline bool artTransformValid(const RE::NiTransform& t);
inline bool correctArtPosition(ArtSlot& a,RE::NiAVObject& weapon,RE::NiAVObject& root){
    if(!a.anchorValid||!root.parent||&root==&weapon||!artTransformValid(weapon.world)||!artTransformValid(root.parent->world))return false;
    for(auto parent=weapon.parent;parent;parent=parent->parent)if(parent==&root)return false;
    RE::NiTransform want{};
    want.rotate.entry[0]={1,0,0,0};want.rotate.entry[1]={0,1,0,0};want.rotate.entry[2]={0,0,1,0};
    want.translate=weapon.world*a.anchorLocal;want.scale=a.visualScale;
    auto local=root.parent->world.Invert()*want;
    if(!artTransformValid(local))return false;
    root.local=local;
    return true;
}
inline void artPositionHook(RE::ModelReferenceEffect* effect){
    // Preserve the vanilla update for all effects, including ours. Only
    // main-game-task thread accesses the registry; no scene writes off-thread.
    originalArtPosition(effect);
    if(!artTaskThread){++artOtherThreadHits;return;}
    if(!artBackend||!enabled)return;
    for(auto& [key,a]:arts){
        if(a.effect.get()!=effect||!a.anchorValid||a.failed||effect->finished)continue;
        auto ref=effect->target.get();
        auto weapon=ref?ref->Get3D():nullptr;
        auto root=art3D(effect);
        if(!ref||ref->GetFormID()!=a.weaponForm||!weapon||
           reinterpret_cast<std::uintptr_t>(weapon)!=a.weaponRoot||!root||!artAttached(effect))return;
        if(correctArtPosition(a,*weapon,*root)){
            ++artHookHits;
            // The engine's own scene pass updates world transforms.
            // No recursive Update() from inside native effect processing.
            if(!a.hookLogged){a.hookLogged=true;REX::INFO("Native art position hook active {:08X}",a.weaponForm);}
        }
        return;
    }
}
inline void initArtABI(){
    if(artABI)return;
    REL::Relocation<std::uintptr_t> table{REL::ID(833957)};
    REL::Relocation<std::uintptr_t> get3d{REL::ID(2226486)},position{REL::ID(2226489)},attached{REL::ID(2226495)};
    auto entries=reinterpret_cast<const std::uintptr_t*>(table.address());
    if(entries[0x2C]!=get3d.address()||entries[0x40]!=position.address()||entries[0x42]!=attached.address()){
        REX::WARN("Native art ABI signature mismatch: prototype disabled");return;
    }
    artVtable=table.address();artABI=true;
}
inline bool ensureArtHook(){
    if(artHookInstalled)return true;
    if(!artABI)return false;
    REL::Relocation<std::uintptr_t> table{REL::ID(833957)};
    REL::Relocation<std::uintptr_t> position{REL::ID(2226489)};
    auto entries=reinterpret_cast<const std::uintptr_t*>(table.address());
    if(entries[0x40]!=position.address()){
        REX::WARN("Native art UpdatePosition already patched; using placed fallback");return false;
    }
    originalArtPosition=reinterpret_cast<ArtPositionFn>(position.address());
    table.write_vfunc(0x40,artPositionHook);
    artHookInstalled=true;
    REX::INFO("Native art UpdatePosition hook installed (verified 1.11.240 ABI)");
    return true;
}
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
    initArtABI();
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
        lists->ForEachMagicTempEffect([](RE::BSTempEffect* base){
            if(isArtEffect(base)){
                auto e=static_cast<RE::ModelReferenceEffect*>(base);
                auto form=artForm(e);
                if(form&&std::find(artBases.begin(),artBases.end(),form)!=artBases.end())e->finished=true;
            }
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
    if(model>=artBases.size()||!artBases[model]||!ensureArtHook())return ArtResult::fallback;
    artTaskThread=true;
    auto now=Clock::now();auto& a=arts[key];
    const auto identity=reinterpret_cast<std::uintptr_t>(&weapon);
    if(a.weaponRoot!=identity||a.weaponForm!=item.GetFormID()||a.model!=model){
        finishArt(a);a={};a.weaponRoot=identity;a.weaponForm=item.GetFormID();a.model=model;
    }
    a.last=now;
    if(a.failed)return ArtResult::fallback;
    if(!artTransformValid(weapon.world))return ArtResult::fallback;
    a.anchorLocal=weapon.world.Invert()*p;
    a.anchorValid=std::isfinite(a.anchorLocal.x)&&std::isfinite(a.anchorLocal.y)&&std::isfinite(a.anchorLocal.z);
    a.visualScale=(heightPct/75.f)*std::max(.85f,fade);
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
        if(!isArtEffect(effect)){a.failed=true;REX::WARN("Unexpected art effect type; using placed fallback");return ArtResult::fallback;}
        a.effect.reset(effect);a.created=now;
        if(artLogs++<80)REX::INFO("Art effect requested {:08X}, model {}, id {}",item.GetFormID(),model,effect->effectID);
    }
    auto root=art3D(a.effect.get());
    if(!root||!root->parent||!artAttached(a.effect.get())){
        if(now-a.created<std::chrono::milliseconds(1800))return ArtResult::pending;
        finishArt(a);a.failed=true;
        if(artLogs++<80)REX::WARN("Art effect not attached {:08X}; using placed fallback",item.GetFormID());
        return ArtResult::fallback;
    }
    // Never modify the weapon itself or an ancestor if the runtime returns
    // an unexpected node. Confirm this is the effect's own art clone.
    if(root==&weapon||artForm(a.effect.get())!=artBases[model]){
        finishArt(a);a.failed=true;return ArtResult::fallback;
    }
    for(auto parent=weapon.parent;parent;parent=parent->parent)if(parent==root){
        finishArt(a);a.failed=true;return ArtResult::fallback;
    }
    if(!artTransformValid(root->parent->world)){
        finishArt(a);a.failed=true;return ArtResult::fallback;
    }
    if(!correctArtPosition(a,weapon,*root)){
        finishArt(a);a.failed=true;return ArtResult::fallback;
    }
    styleBeam(root,tier,phase,false);
    RE::NiUpdateData update{};update.camera=RE::Main::WorldRootCamera();root->Update(update);
    if(!a.ready){
        a.ready=true;
        bool underWeapon=false;unsigned depth=0;
        for(auto parent=root->parent;parent&&depth++<64;parent=parent->parent)if(parent==&weapon){underWeapon=true;break;}
        if(artLogs++<80)REX::INFO("Art effect ready {:08X}: attached to weapon subtree {}, anchor ({:.2f},{:.2f},{:.2f})",item.GetFormID(),underWeapon,p.x,p.y,p.z);
    }
    static Clock::time_point lastStats{};
    if(debugLog&&now-lastStats>std::chrono::seconds(10)){lastStats=now;REX::INFO("Art synchronization: {} native corrections, {} other-thread passthroughs",artHookHits.load(),artOtherThreadHits.load());}
    return ArtResult::ready;
}
