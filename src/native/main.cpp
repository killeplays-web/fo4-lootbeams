// SPDX-License-Identifier: GPL-3.0-or-later
#include <RE/Fallout.h>
#include <F4SE/F4SE.h>
#include "lootbeams/calibration.hpp"
#include "death_drop.hpp"
#include "visual.hpp"
#include <atomic>
#include <chrono>
#include <thread>
#include <unordered_set>

namespace {
using namespace lootbeams;
using namespace std::chrono_literals;
std::atomic_uint64_t generation{0};
std::atomic_bool active{false}, queued{false}, started{false};
Calibration calibration;
std::unordered_set<Key> reported;
std::unordered_map<Key,RE::ObjectRefHandle> recentDrops;
std::unordered_map<Key,std::chrono::steady_clock::time_point> dropExpiry;
float radius=1800.f;
constexpr auto runtime=REL::Version{1,11,240,0};
struct Snapshot { RE::ObjectRefHandle handle; Candidate candidate; Rating rating; Vec3 position; };
std::vector<Snapshot> snapshot; // main-thread only, no owning scene pointers
using Data=RE::TESObjectWEAP::InstanceData;
Category category(RE::TESObjectWEAP& w,const Data& d){
    auto has=[&](const char* s){
        // Instance keyword data takes precedence when present.
        return d.keywords?d.keywords->HasKeywordString(s):w.HasKeywordString(s);
    };
    if(w.IsThrownWeapon())return Category::thrown;
    if(w.IsMeleeWeapon() || has("WeaponTypeUnarmed"))return Category::melee;
    for(auto s:{"WeaponTypeFatman","WeaponTypeMissileLauncher","WeaponTypeBroadsider","WeaponTypeFlamer","WeaponTypeGatlingLaser","WeaponTypeMinigun","WeaponTypeJunkJet"})
        if(has(s))return Category::heavy;
    if(has("WeaponTypeShotgun"))return Category::shotgun;
    if(has("WeaponTypeRifle"))return Category::rifle;
    if(has("WeaponTypePistol"))return Category::pistol;
    return Category::other;
}
Stats stats(const Data& d){
    float damage=d.attackDamage;
    if(d.damageTypes)for(auto& entry:*d.damageTypes) damage+=static_cast<float>(entry.second.i);
    const bool gun=d.type.get()==RE::WEAPON_TYPE::kGun;
    return {damage,float(d.value),gun?std::optional<float>(d.ammoCapacity):std::nullopt,
        gun?std::optional<float>(d.maxRange):std::nullopt,
        gun?std::optional<float>(std::max(0,int(d.accuracyBonus))):std::nullopt,
        d.speed>0?std::optional<float>(d.speed):std::nullopt};
}
bool legendary(const RE::ExtraDataList* extra){
    if(!extra)return false;
    auto mods=extra->GetByType<RE::BGSObjectInstanceExtra>();
    if(!mods||!mods->values)return false;
    for(auto& entry:mods->GetIndexData()){
        if(entry.disabled)continue;
        auto mod=RE::TESForm::GetFormByID<RE::BGSMod::Attachment::Mod>(entry.objectID);
        if(!mod)continue;
        auto slot=RE::BGSKeyword::GetTypedKeywordByIndex(RE::KeywordType::kAttachPoint,mod->attachPoint.keywordIndex);
        if(slot && slot->formEditorID=="ap_Legendary")return true;
    }
    return false;
}
void calibrate(){
    calibration=Calibration{};
    unsigned count=0;
    if(auto data=RE::TESDataHandler::GetSingleton()){
        for(auto w:data->GetFormArray<RE::TESObjectWEAP>()){
            if(!w || w->IsBoundWeapon() || w->IsEmbeddedWeapon())continue;
            calibration.add(category(*w,w->weaponData),stats(w->weaponData));++count;
        }
    }
    calibration.finish();
    REX::INFO("Calibrated {} weapon base forms",count);
}
void scan(){
    snapshot.clear();
    if(!active.load())return;
    auto player=RE::PlayerCharacter::GetSingleton();
    auto tes=RE::TES::GetSingleton();
    auto ui=RE::UI::GetSingleton();
    if(!player||!tes||!player->GetParentCell()||!ui||ui->menuMode>0||ui->GetMenuOpen(RE::BSFixedString("LoadingMenu")))return;
    deathdrop::tick();
    auto at=player->GetPosition();
    std::vector<Snapshot> found;
    auto inspect=[&](RE::TESObjectREFR* ref){
        using Result=RE::BSContainer::ForEachResult;
        if(!ref||ref==player)return Result::kContinue;
        auto obj=ref->GetObjectReference();
        auto w=obj?obj->As<RE::TESObjectWEAP>():nullptr;
        if(!w||ref->IsDisabled()||ref->IsDeleted()||!ref->GetParentCell()||!ref->Get3D())return Result::kContinue;
        if(!weaponfilter::eligible(*w,ref->extraList.get(),false))return Result::kContinue;
        auto p=visual::center(*ref->Get3D(),*ref);float dist=length({p.x-at.x,p.y-at.y,p.z-at.z});
        if(!std::isfinite(dist)||dist>=radius)return Result::kContinue;
        auto h=ref->GetHandle();if(!h)return Result::kContinue;
        auto extra=ref->extraList.get();
        const Data* d=&w->weaponData;
        bool hasInstance=false;
        if(extra){
            auto instance=extra->GetByType<RE::ExtraInstanceData>();
            // Verify base identity before reading the weapon-specific data layout.
            if(instance && instance->base==w && instance->data){
                d=static_cast<const Data*>(instance->data.get());hasInstance=true;
            }
        }
        auto s=stats(*d);
        auto m=calibration.evaluate(category(*w,*d),s,hasInstance?improvement(stats(w->weaponData),s):std::nullopt,legendary(extra));
        auto r=rate(m);
        Key id=h.get_handle();if(!id)return Result::kContinue;
        found.push_back({h,{id,r.tier,dist,false},r,{p.x,p.y,p.z}});
        return Result::kContinue;
    };
    // The range helper prefilters on the reference position, which can lag
    // physics. Inspect loaded references using their actual 3D world position.
    tes->ForEachReference(inspect);
    auto nowTime=std::chrono::steady_clock::now();
    for(auto h:deathdrop::droppedHandles){auto k=h.get_handle();recentDrops[k]=h;dropExpiry[k]=nowTime+30s;}
    deathdrop::droppedHandles.clear();
    for(auto it=recentDrops.begin();it!=recentDrops.end();){
        if(dropExpiry[it->first]<nowTime){dropExpiry.erase(it->first);it=recentDrops.erase(it);continue;}
        if(auto ref=it->second.get())inspect(ref.get());
        ++it;
    }
    // Keep bounded nearest set; sort once, avoid a quadratic lookup.
    std::sort(found.begin(),found.end(),[](auto& a,auto& b){
        float pa=.90f*(1-a.candidate.distance/radius)+.10f*static_cast<unsigned>(a.candidate.tier)/5.f;
        float pb=.90f*(1-b.candidate.distance/radius)+.10f*static_cast<unsigned>(b.candidate.tier)/5.f;
        return pa==pb?a.candidate.key<b.candidate.key:pa>pb;
    });
    std::unordered_set<Key> now;
    for(auto& s:found){
        if(!now.insert(s.candidate.key).second)continue;
        if(!reported.contains(s.candidate.key))
            REX::INFO("Weapon handle {:08X}: tier {}, score {:.2f}, evidence {:.2f}, distance {:.0f}",s.candidate.key,static_cast<unsigned>(s.rating.tier),s.rating.score,s.rating.coverage,s.candidate.distance);
        snapshot.push_back(s);
        if(snapshot.size()==64)break;
    }
    reported=std::move(now);
    static auto lastLog=std::chrono::steady_clock::time_point{};
    if(visual::debugLog&&nowTime-lastLog>10s){lastLog=nowTime;REX::INFO("Scan summary: {} candidates, {} selected, nearest {:.0f}, {} tracked drops",found.size(),snapshot.size(),snapshot.empty()?-1.f:snapshot.front().candidate.distance,recentDrops.size());}
}
settings::Values currentSettings;
void loop(){
    for(;;){
        std::this_thread::sleep_for(16ms);
        if(!active.load()||queued.exchange(true))continue;
        auto tasks=F4SE::GetTaskInterface();
        if(!tasks){queued=false;continue;}
        tasks->AddTask([epoch=generation.load()]{
            struct Reset{~Reset(){queued=false;}} reset;
            if(!active.load()||generation.load()!=epoch)return;
            using Clock=std::chrono::steady_clock;
            static auto last=Clock::now(),lastScan=last-1s,lastConfig=last-2s;
            auto now=Clock::now();float dt=std::clamp(std::chrono::duration<float>(now-last).count(),0.f,.1f);last=now;
            auto ui=RE::UI::GetSingleton();auto player=RE::PlayerCharacter::GetSingleton();
            if(!ui||!player||!player->GetParentCell()||ui->GetMenuOpen(RE::BSFixedString("LoadingMenu"))){
                visual::clear();visual::weaponAnchors.clear();snapshot.clear();lastScan=now-1s;return;
            }
            if(ui->menuMode>0){visual::lateSession.store(false,std::memory_order_release);lastScan=now-1s;lastConfig=now-2s;return;}
            if(now-lastConfig>=1s){lastConfig=now;auto values=settings::read();if(values!=currentSettings){REX::INFO("Applying changed settings without clearing active world references");currentSettings=std::move(values);visual::loadConfig(currentSettings);deathdrop::loadConfig(currentSettings);radius=visual::range;lastScan=now-1s;}}
            if(now-lastScan>=250ms){scan();lastScan=now;}
            deathdrop::tickLaunches();
            visual::tick(snapshot,dt);
        });
    }
}
void message(F4SE::MessagingInterface::Message* m){
    switch(m->type){
    case F4SE::MessagingInterface::kGameDataReady:
        calibrate();
        deathdrop::registerSink();
        visual::initLights();
        if(!started.exchange(true))std::thread(loop).detach();
        break;
    case F4SE::MessagingInterface::kPreLoadGame:
        active=false;++generation;visual::clear();visual::weaponAnchors.clear();deathdrop::clear();snapshot.clear();reported.clear();recentDrops.clear();dropExpiry.clear();break;
    case F4SE::MessagingInterface::kPostLoadGame:
    case F4SE::MessagingInterface::kNewGame:
        ++generation;visual::clear();visual::sweepSavedArts();visual::weaponAnchors.clear();currentSettings=settings::read();visual::loadConfig(currentSettings);radius=visual::range;snapshot.clear();reported.clear();recentDrops.clear();dropExpiry.clear();deathdrop::begin(currentSettings);active=true;break;
    default:break;
    }
}
}
F4SE_PLUGIN_LOAD(const F4SE::LoadInterface* f4se){
    if(f4se->RuntimeVersion()!=runtime)return false;
    F4SE::Init(f4se);
    auto messaging=F4SE::GetMessagingInterface();
    if(!messaging||!F4SE::GetTaskInterface())return false;
    if(!messaging->RegisterListener(message))return false;
    if(settings::number(settings::read(),"main:bLatePlacedSync",1,0,1))
        visual::installLatePlacedHook();
    else REX::INFO("Render follow hook skipped at startup");
    REX::INFO("LootBeams native runtime initialized");
    return true;
}
