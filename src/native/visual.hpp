#pragma once
#include <RE/Fallout.h>
#include <F4SE/F4SE.h>
#include "lootbeams/core.hpp"
#include "lootbeams/anchor.hpp"
#include "lootbeams/surface.hpp"
#include "lootbeams/pose.hpp"
#include <cstring>
#include <atomic>
#include <mutex>
#include <shared_mutex>
#include "lootbeams/settings.hpp"
#include <array>
#include <fstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <chrono>

namespace lootbeams::visual {
using Clock=std::chrono::steady_clock;
inline unsigned maxBeams=32,maxLights=4,minTier=0;
inline bool enabled=true, particles=false;
inline bool debugLog=true;
inline bool worldRootBackend=false;
inline bool placedBackend=true;
inline bool artBackend=false;
inline bool lateArtSync=true;
inline bool solidProbe=false;
inline bool follow3D=true,latePlacedSync=true;
inline std::recursive_mutex placedMutex;
inline std::atomic_bool lateSession{false};
inline thread_local bool insideVisualTask=false;
inline bool lateHookInstalled=false;
inline std::atomic_uint64_t lateFrames{0},lateCorrections{0},lateBusy{0},lateInvalid{0};
inline RE::NiTransform identityTransform(){
    RE::NiTransform t{};
    t.rotate.entry[0]={1,0,0,0};t.rotate.entry[1]={0,1,0,0};t.rotate.entry[2]={0,0,1,0};
    t.translate={0,0,0};t.scale=1.f;return t;
}
// Fallout4.exe 1.11.240 NiBound transform 0x16D5EF0 and world
// composition 0x344820 use column-vector storage. Do not use CommonLib
// NiTransform operator* or Invert() on these engine matrices.
inline pose::Transform enginePose(const RE::NiTransform& t){
    pose::Mat columns{};
    for(unsigned i=0;i<3;++i)columns[i]={t.rotate.entry[i][0],t.rotate.entry[i][1],t.rotate.entry[i][2]};
    return pose::fromColumns(columns,{t.translate.x,t.translate.y,t.translate.z},t.scale);
}
inline RE::NiTransform engineTransform(const pose::Transform& p){
    RE::NiTransform result{};
    auto columns=pose::toColumns(p);
    for(unsigned i=0;i<3;++i)result.rotate.entry[i]={columns[i].x,columns[i].y,columns[i].z,0};
    result.translate={p.translation.x,p.translation.y,p.translation.z};result.scale=p.scale;
    return result;
}
inline RE::NiPoint3 enginePoint(const RE::NiTransform& t,RE::NiPoint3 p){
    auto q=pose::world(enginePose(t),{p.x,p.y,p.z});
    return {q.x,q.y,q.z};
}
inline std::optional<RE::NiPoint3> engineLocalPoint(const RE::NiTransform& t,RE::NiPoint3 p){
    auto q=pose::localPoint(enginePose(t),{p.x,p.y,p.z});
    if(!q)return {};return RE::NiPoint3{q->x,q->y,q->z};
}
inline RE::NiTransform engineCompose(const RE::NiTransform& a,const RE::NiTransform& b){
    return engineTransform(pose::compose(enginePose(a),enginePose(b)));
}
inline std::optional<RE::NiTransform> engineRelative(const RE::NiTransform& parent,const RE::NiTransform& world){
    auto q=pose::relativeTo(enginePose(parent),enginePose(world));
    if(!q)return {};return engineTransform(*q);
}
inline std::optional<RE::NiTransform> uprightLocal(const RE::NiTransform& parent,RE::NiPoint3 p,float scale){
    auto q=pose::uprightLocal(enginePose(parent),{p.x,p.y,p.z},scale);
    if(!q)return {};return engineTransform(*q);
}
inline float range=1800.f;
inline unsigned palette=0;
inline float heightPct=75.f,widthPct=90.f,haloPct=100.f,corePct=100.f,glowPct=100.f,lightPct=100.f,lightRangePct=100.f;
inline constexpr std::array<std::array<Color,5>,3> accessibleColors{{
    {{{0.949020f,0.949020f,0.949020f},{0.337255f,0.705882f,0.913725f},{0.901961f,0.623529f,0.000000f},{0.000000f,0.447059f,0.698039f},{0.941176f,0.894118f,0.258824f}}},
    {{{0.949020f,0.949020f,0.949020f},{0.337255f,0.705882f,0.913725f},{0.901961f,0.623529f,0.000000f},{0.800000f,0.474510f,0.654902f},{0.941176f,0.894118f,0.258824f}}},
    {{{0.949020f,0.949020f,0.949020f},{0.000000f,0.619608f,0.450980f},{0.901961f,0.623529f,0.000000f},{0.835294f,0.368627f,0.000000f},{0.800000f,0.474510f,0.654902f}}}
}};
inline Color rarityColor(unsigned tier){return palette&&tier<5?accessibleColors[palette-1][tier]:styles[tier].color;}
inline unsigned modelIndex(unsigned tier){return palette&&tier<5?6+(palette-1)*5+tier:tier;}
inline void loadConfig(const settings::Values& values){
 std::lock_guard lock(placedMutex);
 auto n=[&](const char* key,int fallback,int lo,int hi){return settings::number(values,std::string("main:")+key,fallback,lo,hi);};
 enabled=n("bEnabled",1,0,1);particles=n("bParticles",0,0,1);
 debugLog=n("bDebugLog",1,0,1);worldRootBackend=n("bWorldRootBackend",0,0,1);
 placedBackend=n("bNativeBeamRefs",1,0,1);artBackend=false;
 if(n("bNativeArtObjects",0,0,1)){placedBackend=true;REX::WARN("Native art attachment retired in v0.3.3; using placed beams");}
 solidProbe=n("bSolidBeamProbe",0,0,1);follow3D=n("bSmoothFollow",1,0,1);
 lateArtSync=n("bLateArtSync",1,0,1);latePlacedSync=n("bLatePlacedSync",1,0,1);
 maxBeams=n("iMaxBeams",32,1,40);maxLights=n("iMaxLights",4,0,64);
 minTier=n("iMinimumRarity",0,0,4);range=static_cast<float>(n("iDistance",1800,300,3000));
 palette=n("iColorPalette",0,0,3);
 heightPct=static_cast<float>(n("iHeightPercent",75,50,125));
 widthPct=static_cast<float>(n("iWidthPercent",90,50,150));
 haloPct=static_cast<float>(n("iHaloPercent",100,0,150));
 corePct=static_cast<float>(n("iCoreOpacity",100,0,100));
 glowPct=static_cast<float>(n("iGlowOpacity",100,0,100));
 lightPct=static_cast<float>(n("iLightIntensity",100,0,150));
 lightRangePct=static_cast<float>(n("iLightRadius",100,50,150));
 REX::INFO("Settings: height {}, width {}, palette {}, core {}, glow {}, placed {}, follow {}",heightPct,widthPct,palette,corePct,glowPct,placedBackend,follow3D);
}
inline std::array<RE::NiPointer<RE::NiNode>,6> models;
inline unsigned attachLogs=0, failureLogs=0, lightLogs=0;

inline std::array<bool,6> tried{};
inline RE::NiNode* model(unsigned tier){
    if(tier>=models.size())return nullptr;
    if(!tried[tier]){
        tried[tier]=true;
        RE::BSModelDB::DBTraits::ArgsType args{};
        args.lodFadeMult=RE::ENUM_LOD_MULT::kNone;args.loadLevel=0;args.prepareAfterLoad=1;args.performProcess=1;args.loadTextures=1;
        auto path=std::format("Effects\\LootBeams\\Tier{}.nif",tier);
        auto err=RE::BSModelDB::Demand(path.c_str(),&models[tier],args);
        if(err!=RE::BSResource::ErrorCode::kNone||!models[tier]){
            models[tier].reset();REX::WARN("LootBeams mesh unavailable: {}",path);
        }else{
            unsigned geo=0,effects=0,boundTextures=0;
            for(auto& child:models[tier]->children){
                if(!child)continue;
                if(auto g=child->IsGeometry()){
                    ++geo;
                    for(auto& property:g->properties){
                        auto shader=netimmerse_cast<RE::BSShaderProperty*>(property.get());
                        if(shader&&shader->material&&shader->material->GetType()==RE::BSShaderMaterial::Type::kEffect){
                            ++effects;
                            // Exact-runtime read-only inspection of BSEffectShaderMaterial
                            // base texture NiPointer at +0x58, also used by Loot Shine.
                            auto addr=reinterpret_cast<std::uintptr_t>(shader->material);
                            bool bound=*reinterpret_cast<void* const*>(addr+0x58)!=nullptr;
                            boundTextures+=bound;
                            if(debugLog)REX::INFO("Tier {} shape {}: base texture {}",tier,child->name.c_str(),bound?"bound":"NULL");
                        }
                    }
                }
            }
            REX::INFO("Beam model tier {}: {} geometry, {} effect materials, {} bound textures",tier,geo,effects,boundTextures);
        }
    }
    return models[tier].get();
}
inline RE::NiPointer<RE::NiNode> clone(RE::NiNode* source){
    if(!source)return {};
    RE::NiCloningProcess p{};p.copyType=RE::NiCloningProcess::CopyType::kCopyExact;p.appendChar='$';p.scale={1,1,1};
    auto made=source->CreateClone(p);if(!made)return {};
    RE::NiPointer<RE::NiObject> hold{made};source->ProcessClone(p);
    auto node=made->IsNode();return node?RE::NiPointer<RE::NiNode>{node}:RE::NiPointer<RE::NiNode>{};
}
struct Beam {
    RE::NiPointer<RE::NiNode> parent,node;
    RE::NiPointer<RE::NiAVObject> root;
    RE::NiPoint3 centerLocal{};
    unsigned tier{};
    float fade=0;
};
inline std::unordered_map<Key,Beam> beams;
inline void updateBounds(RE::NiNode* parent){
    // Only the owned subtree is explicitly updated. The engine's upward
    // update propagates changes; never recalculate unrelated world branches.
    if(parent)parent->UpdateWorldBound();
}
inline RE::NiPointer<RE::NiNode> anchor;
inline RE::NiNode* worldAnchor(){
    auto world=RE::Main::GetWorldRootNode();
    if(!world)return nullptr;
    if(anchor&&anchor->parent==world)return anchor.get();
    if(anchor)return nullptr; // tick clears old tree before rebuilding
    anchor=RE::NiPointer<RE::NiNode>{new RE::NiNode(64)};
    anchor->local.rotate.entry[0]={1,0,0,0};
    anchor->local.rotate.entry[1]={0,1,0,0};
    anchor->local.rotate.entry[2]={0,0,1,0};
    anchor->local.translate={0,0,0};anchor->local.scale=1;
    world->AttachChild(anchor.get(),true);
    if(anchor->parent!=world){anchor.reset();return nullptr;}
    RE::NiUpdateData u{};anchor->Update(u);
    REX::INFO("LootBeams independent world anchor attached");
    return anchor.get();
}
inline void detach(Beam& b){
    if(b.parent&&b.node&&b.node->parent==b.parent.get()){
        b.parent->DetachChild(b.node.get());
        updateBounds(b.parent.get());
    }
    b.node.reset();b.parent.reset();b.root.reset();
}
struct Light {
    RE::TESObjectLIGH* base=nullptr;
    RE::TESObjectREFR* ref=nullptr;
    Key key=0;unsigned tier=0;
    RE::TESObjectCELL* cell=nullptr;
    RE::NiPoint3 pos{};
    Clock::time_point available{};
    unsigned appliedColor=0,appliedRadius=0;
    float appliedFade=0;
};
inline std::array<Light,64> lights;
inline void off(Light& l){
    if(l.key||(l.ref&&!l.ref->IsDisabled())){
        if(l.ref&&!l.ref->IsDisabled())l.ref->Disable();
        l.available=Clock::now()+std::chrono::milliseconds(750);
    }
    l.key=0;l.cell=nullptr;
}

// Native engine-managed render objects. The original light IDs are unchanged.
// New movable static bases 809..80E, persistent refs 810..83F, no collisions.
struct Placed {
    RE::TESObjectREFR* ref=nullptr;
    Key key=0;
    RE::TESObjectCELL* cell=nullptr;
    RE::NiPoint3 pos{};
    Clock::time_point last{},assigned{},available{};
    bool seen3D=false, warned=false;
    Clock::time_point nextDiagnostic{};
    RE::NiPoint3 lastAnchor{},logicalRoot{};
    bool sampled=false;
    RE::NiPointer<RE::NiAVObject> lateWeapon,lateMesh,lateBeam;
    RE::NiPoint3 lateLocal{};
    float lateScale=1.f;
    RE::TESFormID lateForm=0;
};
inline std::array<std::array<Placed,8>,21> placed;
inline unsigned placedLogs=0;
struct Recovery {unsigned attempts=0;Clock::time_point expires{};};
inline std::unordered_map<Key,Recovery> recoveries;
inline void resetLate(Placed& b){b.lateWeapon.reset();b.lateMesh.reset();b.lateBeam.reset();b.lateForm=0;}
inline void offPlaced(Placed& b){
    resetLate(b);
    if(b.key||(b.ref&&!b.ref->IsDisabled())){
        if(b.ref&&!b.ref->IsDisabled())b.ref->Disable();
        b.available=Clock::now()+std::chrono::milliseconds(750);
    }
    b.key=0;b.cell=nullptr;b.seen3D=false;b.warned=false;b.last={};b.assigned={};b.nextDiagnostic={};b.sampled=false;
}
inline void initPlaced(){
    auto data=RE::TESDataHandler::GetSingleton();if(!data)return;
    unsigned count=0;
    for(unsigned tier=0;tier<placed.size();++tier){
        auto base=data->LookupForm(tier<6?0x809+tier:0x840+tier-6,"LootBeams.esp");
        for(unsigned i=0;i<placed[tier].size();++i){
            auto ref=data->LookupForm<RE::TESObjectREFR>(tier<6?0x810+tier*8+i:0x850+(tier-6)*8+i,"LootBeams.esp");
            if(ref&&base&&ref->GetObjectReference()==base){placed[tier][i].ref=ref;++count;}
        }
    }
    REX::INFO("Native beam pool: {} / 168 references (requires updated ESP)",count);
}
inline void styleBeam(RE::NiAVObject* root,unsigned tier,float phase,bool probe){
            if(auto node=root->IsNode()){
                unsigned i=0;
                for(auto& child:node->children){
                    if(!child)continue;
                    if(i<3&&!probe){
                        float z=heightPct/75.f;
                        float xy=i==2?std::max(.01f,haloPct/100.f/z):widthPct/90.f/z;
                        // Geometry-only diagonal matrix, no inverse or collision.
                        // Conservative model bounds avoid edge clipping at max width.
                        child->local.rotate.entry[0]={xy,0,0,0};
                        child->local.rotate.entry[1]={0,xy,0,0};
                        child->local.rotate.entry[2]={0,0,1,0};
                        child->SetAppCulled(i==2?haloPct==0.f:i==0?corePct==0.f:glowPct==0.f);
                        if(auto geom=child->IsGeometry()){
                            if(xy>1.001f)geom->modelBound.fRadius=std::max(geom->modelBound.fRadius,i==2?40.f:120.f);
                            // These settings are global, so shared LootBeams-only
                            // shader properties intentionally receive identical values.
                            for(auto& prop:geom->properties){
                                auto shader=netimmerse_cast<RE::BSShaderProperty*>(prop.get());
                                if(shader&&shader->material&&shader->material->GetType()==RE::BSShaderMaterial::Type::kEffect)
                                    shader->SetMaterialAlpha(i==0?corePct/100.f:i==1?glowPct/100.f:1.f);
                            }
                        }
                    }
                    if(i>=3 && !probe){
                        child->SetAppCulled(!particles);
                        float t=std::fmod(phase*.42f+float(i)*.31f,1.f);
                        child->local.translate={std::sin(phase*1.7f+i)*3.f,0.f,6.f+t*styles[tier].height*.60f};
                        child->local.scale=std::max(.05f,std::sin(t*3.14159265f));
                    }
                    ++i;
                }
            }

}
#include "native_art.inc"

inline bool updatePlaced(Placed& b,Key key,unsigned tier,RE::TESObjectREFR& item,RE::NiPoint3 p,RE::NiPoint3 eye,Vec3 cameraRight,float phase,float fade){
    auto cell=item.GetParentCell();if(!b.ref||!cell)return false;
    // Begin inside the selected visual shape, with no fixed upward offset.
    auto now=Clock::now();
    const bool changed=b.key!=key||b.cell!=cell||b.ref->IsDisabled();
    auto delta=b.pos-p;
    float moved=std::hypot(delta.x,delta.y,delta.z);
    auto weapon3D=item.Get3D();
    auto rootPosition=weapon3D?weapon3D->world.translate:p;
    if(!finite({rootPosition.x,rootPosition.y,rootPosition.z}))rootPosition=p;
    auto travel=rootPosition-b.logicalRoot;
    float rootMoved=std::hypot(travel.x,travel.y,travel.z);
    if(changed){
        // Never disable and re-enable a live reference in the same frame.
        if(b.key||(b.ref&&!b.ref->IsDisabled())){offPlaced(b);return false;}
        if(now<b.available)return false;
        using Move=void(*)(RE::TESObjectREFR*,std::uint32_t*,RE::TESObjectCELL*,RE::TESWorldSpace*,RE::NiPoint3*,RE::NiPoint3*);
        static REL::Relocation<Move> move{REL::ID(2254251)};
        std::uint32_t target=0;RE::NiPoint3 rot{};
        move(b.ref,&target,cell,cell->IsInterior()?nullptr:cell->worldSpace,&p,&rot);
        b.ref->Enable(false);
        b.key=key;b.cell=cell;b.pos=p;b.logicalRoot=rootPosition;b.last=now;b.assigned=now;
        if(debugLog&&changed&&placedLogs++<60)REX::INFO("Native beam ref {:08X} -> weapon {:08X}, at ({:.1f},{:.1f},{:.1f})",b.ref->GetFormID(),item.GetFormID(),p.x,p.y,p.z);
    }
    // Rotation around a remote pivot should not repeatedly dirty the
    // reference's saved location. Reconcile streaming position only when
    // significantly displaced; exact visual pose is updated below.
    const bool has3D=b.ref->Get3D()!=nullptr;
    if(!changed && (follow3D&&has3D?rootMoved>48.f:moved>1.f) &&
       now-b.last>=std::chrono::milliseconds(follow3D&&has3D?500:50)){
        b.ref->SetLocationOnReference(p);
        if(!follow3D||!has3D)b.ref->Update3DPosition(false);
        b.pos=p;b.logicalRoot=rootPosition;b.last=now;
    }
    auto loaded=b.ref->Get3D();
    if(loaded&&loaded->parent){
        auto root=loaded;
        recoveries.erase(key);
        if(!solidProbe)if(auto node=root->IsNode()){
            unsigned index=0;
            for(auto& child:node->children)if(child){if(index>=3)child->SetAppCulled(!particles);++index;}
        }
        if(root->parent && std::isfinite(root->parent->world.scale) && std::abs(root->parent->world.scale)>.001f){
            RE::NiTransform want{};
            // Fixed world-up star. Do not rotate the main beam with the camera:
            // its three faces already cover every azimuth.
            want.rotate.entry[0]={1,0,0,0};
            want.rotate.entry[1]={0,1,0,0};
            want.rotate.entry[2]={0,0,1,0};
            want.translate=follow3D?p:b.pos;
            want.scale=(solidProbe?1.f:heightPct/75.f)*std::max(.85f,fade);
            // Compare to the previous requested pose before correcting;
            // this detects unexpected native repositioning independently
            // of normal weapon movement.
            if(b.sampled&&follow3D&&now>=b.nextDiagnostic){
                float drift=std::hypot(root->world.translate.x-b.lastAnchor.x,
                    root->world.translate.y-b.lastAnchor.y,root->world.translate.z-b.lastAnchor.z);
                if(std::isfinite(drift)&&drift>3.f){
                    b.nextDiagnostic=now+std::chrono::seconds(3);
                    REX::WARN("Placed beam pre-update drift {:08X}: {:.2f} units",item.GetFormID(),drift);
                }
            }
            auto local=uprightLocal(root->parent->world,want.translate,want.scale);
            if(!local){if(now>=b.nextDiagnostic){b.nextDiagnostic=now+std::chrono::seconds(3);REX::WARN("Invalid beam parent transform {:08X}",item.GetFormID());}return true;}
            root->local=*local;
            styleBeam(root,tier,phase,solidProbe);
            RE::NiUpdateData update{};update.camera=RE::Main::WorldRootCamera();
            root->Update(update);
            const auto error=root->world.translate-want.translate;
            b.lastAnchor=want.translate;b.sampled=true;
            float residual=std::hypot(error.x,error.y,error.z);
            if(std::isfinite(residual)&&residual>2.f&&now>=b.nextDiagnostic){
                b.nextDiagnostic=now+std::chrono::seconds(3);
                REX::WARN("Placed beam post-update mismatch {:08X}: {:.2f} units",item.GetFormID(),residual);
            }
        }
        if(!b.seen3D){
            b.seen3D=true;
            if(debugLog&&placedLogs++<60)REX::INFO("Native beam {:08X}: engine 3D loaded, parent {}, radius {:.1f}, world ({:.1f},{:.1f},{:.1f})",b.ref->GetFormID(),root->parent!=nullptr,root->worldBound.fRadius,root->world.translate.x,root->world.translate.y,root->world.translate.z);
        }
    }else if(now-b.assigned>std::chrono::seconds(3)){
        // Unattached distant objects are normal; recover only nearby objects
        // with a loaded weapon in the scene, at most twice per 30s per key.
        auto deltaEye=p-eye;
        auto near=std::hypot(deltaEye.x,deltaEye.y,deltaEye.z)<600.f;
        auto weaponRoot=item.Get3D();
        if(near&&weaponRoot&&weaponRoot->parent){
            auto& rec=recoveries[key];
            if(now>=rec.expires){rec={0,now+std::chrono::seconds(30)};}
            if(rec.attempts<2){
                ++rec.attempts;
                REX::WARN("Recovering unattached beam {:08X}, attempt {}",b.ref->GetFormID(),rec.attempts);
                offPlaced(b);return false;
            }
        }
        if(!b.warned){b.warned=true;REX::WARN("Native beam {:08X} not attached (3D {}, nearby {})",b.ref->GetFormID(),loaded!=nullptr,near);}
    }
    return true;
}

inline void clear(){
    lateSession.store(false,std::memory_order_release);
    std::lock_guard lock(placedMutex);
    for(auto& [k,b]:beams)detach(b);
    beams.clear();recoveries.clear();clearArts();
    if(anchor&&anchor->parent)anchor->parent->DetachChild(anchor.get());
    anchor.reset();
    for(auto& l:lights)off(l);
    for(auto& tier:placed)for(auto& b:tier)offPlaced(b);
}
inline void initLights(){
    std::lock_guard lock(placedMutex);
    auto d=RE::TESDataHandler::GetSingleton();if(!d)return;
    constexpr std::array<unsigned,4> bases{0x800,0x803,0x805,0x807};
    constexpr std::array<unsigned,4> refs{0x802,0x804,0x806,0x808};
    for(unsigned i=0;i<lights.size();++i){
        auto& l=lights[i];
        const unsigned bid=i<4?bases[i]:0x900+(i-4)*2;
        const unsigned rid=i<4?refs[i]:bid+1;
        l.base=d->LookupForm<RE::TESObjectLIGH>(bid,"LootBeams.esp");
        l.ref=d->LookupForm<RE::TESObjectREFR>(rid,"LootBeams.esp");
        if(!l.base||!l.ref||l.ref->GetObjectReference()!=l.base){l={};continue;}
        // Copy attenuation from a plain vanilla point light, not another pool entry.
        for(auto src:d->GetFormArray<RE::TESObjectLIGH>()){
            if(!src||src==l.base||src->GetFormID()>=0x01000000||src->data.radius<100||src->fade<=0||(src->data.flags&(0x400|0x800|0x1000|0x4000|0x10000|0x20000|0x100000)))continue;
            auto& a=l.base->data;auto& b=src->data;
            a.fallOffExponent=b.fallOffExponent;a.nearDistance=b.nearDistance;
            a.attenConstant=b.attenConstant;a.attenScalar=b.attenScalar;a.attenExponent=b.attenExponent;break;
        }
    }
    initPlaced();initArts();
    REX::INFO("LootBeams: {} light slots found",std::count_if(lights.begin(),lights.end(),[](auto& l){return l.ref!=nullptr;}));
}
inline unsigned color(Color c){
    auto b=[](float x){return static_cast<unsigned>(std::lround(unit(x)*255));};
    return b(c.r)|(b(c.g)<<8)|(b(c.b)<<16);
}
inline float distance(RE::NiPoint3 a,RE::NiPoint3 b){return std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);}
inline void setLight(Light& l,Key key,unsigned tier,RE::TESObjectREFR& item,RE::NiPoint3 pos,float fade,unsigned& activationBudget,unsigned& refreshBudget){
    if(!l.ref||!l.base||tier>=styles.size())return;
    auto cell=item.GetParentCell();if(!cell)return;
    pos.z+=12;
    // Exact AE address-library ID previously used in sibling Loot Shine.
    // No renderer memory writes or hard-coded NiLight field offsets.
    using Move=void(*)(RE::TESObjectREFR*,std::uint32_t*,RE::TESObjectCELL*,RE::TESWorldSpace*,RE::NiPoint3*,RE::NiPoint3*);
    const auto& s=styles[tier];
    const auto desiredColor=color(rarityColor(tier));
    const auto desiredRadius=static_cast<unsigned>(s.lightRadius*1.65f*lightRangePct/100.f);
    const auto desiredFade=std::min(2.f,s.lightStrength*1.8f*lightPct/100.f);
    bool changed=l.key!=key||l.tier!=tier||l.cell!=cell||l.ref->IsDisabled();
    bool styleChanged=l.appliedColor!=desiredColor||l.appliedRadius!=desiredRadius||l.appliedFade!=desiredFade;
    if(l.key&&(changed||styleChanged)){
        if(refreshBudget){--refreshBudget;off(l);}
        return;
    }
    if(!l.key){
        if(Clock::now()<l.available||!activationBudget)return;
        if(!l.ref->IsDisabled()){off(l);return;}
        --activationBudget;
        l.base->data.color=desiredColor;l.base->data.radius=desiredRadius;
        l.base->fade=desiredFade;
        l.appliedColor=desiredColor;l.appliedRadius=desiredRadius;l.appliedFade=desiredFade;
        std::uint32_t target=0;RE::NiPoint3 rot{};
        static REL::Relocation<Move> move{REL::ID(2254251)};
        move(l.ref,&target,cell,cell->IsInterior()?nullptr:cell->worldSpace,&pos,&rot);
        l.ref->Enable(false);l.key=key;l.tier=tier;l.cell=cell;l.pos=pos;
        if(debugLog&&lightLogs++<40)REX::INFO("Light slot {:08X} -> handle {:08X} tier {} at ({:.1f},{:.1f},{:.1f})",l.ref->GetFormID(),key,tier,pos.x,pos.y,pos.z);
    }
    if(distance(l.pos,pos)>4.f){l.ref->SetLocationOnReference(pos);l.ref->Update3DPosition(false);l.pos=pos;}
    if(l.ref->extraList)if(auto e=l.ref->extraList->GetByType<RE::ExtraLight>())e->lightdata.wantDimmer=std::max(.65f,unit(fade));
}
inline RE::NiPoint3 center(RE::NiAVObject& root,RE::TESObjectREFR& item){
    auto p=root.worldBound.center;float r=root.worldBound.fRadius;
    auto rootPos=root.world.translate;
    if(!finite({rootPos.x,rootPos.y,rootPos.z}))rootPos=item.GetPosition();
    if(!std::isfinite(r)||r<=0||r>256||!finite({p.x,p.y,p.z})||distance(p,rootPos)>256.f)p=rootPos;
    return p;
}
#include "anchor_runtime.inc"
#include "late_placed.inc"

inline bool place(Beam& b,RE::NiAVObject& root,RE::TESObjectREFR& item,RE::NiPoint3 eye,Vec3 cameraRight,float dt,float phase,float d){
    auto parent=worldRootBackend?worldAnchor():root.parent;
    if(!parent&&!worldRootBackend)parent=worldAnchor();
    if(!parent||!std::isfinite(parent->world.scale)||std::abs(parent->world.scale)<.001f)return false;
    if(b.root.get()!=&root||b.parent.get()!=parent||!b.node||b.node->parent!=parent){
        detach(b);b.node=clone(model(b.tier));if(!b.node){if(failureLogs++<20)REX::WARN("Beam clone failed tier {}",b.tier);return false;}
        b.parent=RE::NiPointer<RE::NiNode>{parent};b.root=RE::NiPointer<RE::NiAVObject>{&root};
        if(!std::isfinite(root.world.scale)||std::abs(root.world.scale)<.001f){detach(b);return false;}
        auto p=weaponAnchor(item.GetHandle().get_handle(),root,item,dt);b.centerLocal=engineLocalPoint(root.world,p).value_or(RE::NiPoint3{});
        parent->AttachChild(b.node.get(),true);
        if(b.node->parent!=parent){if(failureLogs++<20)REX::WARN("Beam attach failed");detach(b);return false;}
        b.node->CullNode(false);
        if(debugLog&&attachLogs++<40)REX::INFO("Attached beam for {:08X} tier {} root world ({:.1f},{:.1f},{:.1f}) ref ({:.1f},{:.1f},{:.1f})",item.GetFormID(),b.tier,p.x,p.y,p.z,item.GetPosition().x,item.GetPosition().y,item.GetPosition().z);
    }
    auto p=weaponAnchor(item.GetHandle().get_handle(),root,item,dt);
    if(!finite({p.x,p.y,p.z}))return false;
    float target=distanceFade(d,range*.76f,range);
    b.fade=std::min(target,b.fade+dt*5.f);
    auto right=beamRight({p.x,p.y,p.z},{eye.x,eye.y,eye.z},cameraRight);
    RE::NiTransform want{};
    want.rotate.entry[0]={right.x,right.y,0,0};
    want.rotate.entry[1]={-right.y,right.x,0,0};
    want.rotate.entry[2]={0,0,1,0};
    want.translate=p;
    // Scale easing avoids shared shader/material writes between cloned instances.
    want.scale=std::max(.45f,b.fade)*(1.f+.015f*std::sin(phase*2.f));
    auto local=engineRelative(parent->world,want);if(!local)return false;
    b.node->local=*local;
    unsigned i=0;
    for(auto& child:b.node->children){
        if(!child)continue;
        if(i>=3){
            child->SetAppCulled(!particles);
            float t=std::fmod(phase*.38f+float(i)*.31f,1.f);
            child->local.translate={std::sin(phase*1.7f+i)*4.f,0.f,10.f+t*styles[b.tier].height*.84f};
            child->local.scale=std::max(.05f,std::sin(t*3.14159265f));
        }
        ++i;
    }
    RE::NiUpdateData update{};update.camera=RE::Main::WorldRootCamera();b.node->Update(update);updateBounds(parent);
    if(debugLog&&b.fade<.09f&&attachLogs<40&&failureLogs++<20)REX::INFO("Beam bounds radius {:.1f}, world ({:.1f},{:.1f},{:.1f}), scale {:.2f}, camera distance {:.1f}, culled {}",b.node->worldBound.fRadius,b.node->world.translate.x,b.node->world.translate.y,b.node->world.translate.z,b.node->world.scale,d,b.node->GetAppCulled());
    return true;
}
template<class Snapshot>
void tick(const std::vector<Snapshot>& snaps,float dt){
    std::lock_guard lock(placedMutex);
    struct TaskGuard {TaskGuard(){insideVisualTask=true;}~TaskGuard(){insideVisualTask=false;}} taskGuard;
    lateSession.store(false,std::memory_order_release);
    if(!enabled){clear();weaponAnchors.clear();return;}
    auto now=Clock::now();
    std::erase_if(recoveries,[&](auto& e){return e.second.expires<=now;});
    std::erase_if(weaponAnchors,[&](auto& e){return now-e.second.last>std::chrono::seconds(60);});
    auto camera=RE::Main::WorldRootCamera();auto world=RE::Main::GetWorldRootNode();if(!camera||!world){clear();return;}
    if(anchor&&anchor->parent!=world)clear();
    auto eye=camera->world.translate;
    auto& matrix=camera->world.rotate.entry;
    Vec3 cr{matrix[0][0],matrix[0][1],matrix[0][2]};
    static float phase=0;phase=std::fmod(phase+dt,1000.f);
    std::unordered_set<Key> keep,keepArt,keepPlaced;
    unsigned artBudget=2;
    struct Live {Key key;unsigned tier;RE::NiPointer<RE::TESObjectREFR> ref;RE::NiPoint3 p;float fade;};
    std::vector<Live> live;std::vector<Candidate> candidates;
    // Retain only references whose palette and backend are still wanted.
    // This also handles palette swaps without destroying unrelated lights.
    std::unordered_map<Key,unsigned> wanted;
    if(placedBackend||artBackend){
        std::array<unsigned,21> counts{};
        for(auto& s:snaps){
            if(wanted.size()>=maxBeams)break;
            auto t=static_cast<unsigned>(s.rating.tier);if(t<minTier||t>=styles.size())continue;
            auto ref=s.handle.get();
            if(!ref||ref->IsDeleted()||ref->IsDisabled()||!ref->GetParentCell()||!ref->Get3D())continue;
            auto p=weaponAnchor(s.candidate.key,*ref->Get3D(),*ref,dt);
            float d=distance(p,eye);if(!std::isfinite(d)||d>=range)continue;
            auto group=solidProbe?5:modelIndex(t);
            if(counts[group]>=placed[group].size())continue;
            if(wanted.emplace(s.candidate.key,group).second)++counts[group];
        }
    }
    for(unsigned group=0;group<placed.size();++group)for(auto& b:placed[group])if(b.key){
        auto it=wanted.find(b.key);if(it==wanted.end()||it->second!=group)offPlaced(b);
    }
    if((placedBackend||artBackend)&&!beams.empty()){for(auto& [k,b]:beams)detach(b);beams.clear();}
    for(auto& s:snaps){
        unsigned tier=static_cast<unsigned>(s.rating.tier);if(tier<minTier||tier>=styles.size())continue;
        auto ref=s.handle.get();
        if(!ref||ref->IsDisabled()||ref->IsDeleted()||!ref->GetParentCell())continue;
        auto root=ref->Get3D();if(!root)continue;
        auto p=weaponAnchor(s.candidate.key,*root,*ref,dt);float d=distance(p,eye);
        if(!std::isfinite(d)||d>=range)continue;
        auto bp=p;float fade=distanceFade(d,range*.76f,range);
        bool useArt=artBackend&&!solidProbe;
        if(keep.size()<maxBeams&&useArt&&wanted.contains(s.candidate.key)){
            // Prefer the cached mesh-root local anchor rather than reconstructing
            // it from separately sampled world transforms during physics motion.
            auto localAnchor=engineLocalPoint(root->world,p).value_or(RE::NiPoint3{});
            if(auto it=weaponAnchors.find(s.candidate.key);it!=weaponAnchors.end()&&
                it->second.rootID==reinterpret_cast<std::uintptr_t>(root)&&
                it->second.formID==ref->GetFormID()&&it->second.fallbackValid)
                localAnchor=it->second.rootLocal;
            const auto result=updateArt(s.candidate.key,tier,*ref,*root,p,localAnchor,phase+float(s.candidate.key%101)*.1f,fade,artBudget);
            if(result!=ArtResult::fallback){keepArt.insert(s.candidate.key);keep.insert(s.candidate.key);}
        }
        if(!keepArt.contains(s.candidate.key)&&keep.size()<maxBeams&&(placedBackend||useArt)&&wanted.contains(s.candidate.key)){
            auto& group=placed[solidProbe?5:modelIndex(tier)];
            auto slot=std::find_if(group.begin(),group.end(),[&](auto& b){return b.key==s.candidate.key;});
            if(slot==group.end())slot=std::find_if(group.begin(),group.end(),[&](auto& b){return b.ref&&!b.key&&now>=b.available&&b.ref->IsDisabled();});
            if(slot!=group.end()&&updatePlaced(*slot,s.candidate.key,tier,*ref,p,eye,cr,phase+float(s.candidate.key%101)*.1f,fade)){
                bindLate(*slot,*root,*ref,p,fade);keep.insert(s.candidate.key);keepPlaced.insert(s.candidate.key);
            }
        }else if(!placedBackend&&!artBackend&&keep.size()<maxBeams){
            auto& b=beams[s.candidate.key];if(b.tier!=tier){detach(b);b.tier=tier;b.fade=0;}
            if(place(b,*root,*ref,eye,cr,dt,phase+float(s.candidate.key%101)*.1f,d)){
                keep.insert(s.candidate.key);bp=p;fade=b.fade;
            }
        }
        bool lit=std::any_of(lights.begin(),lights.end(),[&](auto& l){return l.key==s.candidate.key;});
        candidates.push_back({s.candidate.key,s.rating.tier,d,lit});
        live.push_back({s.candidate.key,tier,ref,bp,fade});
    }
    for(auto it=beams.begin();it!=beams.end();){
        if(!keep.contains(it->first)){detach(it->second);it=beams.erase(it);}else ++it;
    }
    for(auto& group:placed)for(auto& b:group)if(b.key&&!keepPlaced.contains(b.key))offPlaced(b);
    pruneArts(keepArt,now);
    auto keys=select(candidates,lightPct>0.f?maxLights:0,std::min(range,850.f),true);
    for(auto& l:lights)if(l.key&&std::find(keys.begin(),keys.end(),l.key)==keys.end())off(l);
    unsigned activationBudget=4,refreshBudget=2;
    for(auto key:keys){
        auto item=std::find_if(live.begin(),live.end(),[&](auto& v){return v.key==key;});
        if(item==live.end())continue;
        auto slot=std::find_if(lights.begin(),lights.end(),[&](auto& l){return l.key==key;});
        if(slot==lights.end())slot=std::find_if(lights.begin(),lights.end(),[&](auto& l){return !l.key&&l.ref&&now>=l.available&&l.ref->IsDisabled();});
        if(slot!=lights.end())setLight(*slot,key,item->tier,*item->ref,item->p,item->fade,activationBudget,refreshBudget);
    }
    lateSession.store(lateHookInstalled&&latePlacedSync&&follow3D&&placedBackend&&!keepPlaced.empty(),std::memory_order_release);
    static Clock::time_point nextReport{};
    if(lateHookInstalled&&latePlacedSync&&now>=nextReport){
        nextReport=now+std::chrono::seconds(5);
        REX::INFO("Placed late follow: frames {}, corrections {}, busy {}, invalid {}, active {}",lateFrames.load(),lateCorrections.load(),lateBusy.load(),lateInvalid.load(),keepPlaced.size());
    }
}
}
