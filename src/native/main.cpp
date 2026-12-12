// SPDX-License-Identifier: GPL-3.0-or-later
#include <RE/Fallout.h>
#include <F4SE/F4SE.h>
#include "lootbeams/calibration.hpp"
#include "lootbeams/loot.hpp"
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
float radius=1800.f;
constexpr auto runtime=REL::Version{1,11,240,0};
struct Snapshot { RE::ObjectRefHandle handle; Candidate candidate; Rating rating; RE::TESFormID form; std::chrono::steady_clock::time_point dropped; };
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
#include "loot_options.inc"
void scan();
#include "tracking.inc"
void scan(){
    snapshot.clear();
    if(!active.load())return;
    auto player=RE::PlayerCharacter::GetSingleton();
    auto tes=RE::TES::GetSingleton();
    auto ui=RE::UI::GetSingleton();
    if(!player||!tes||!player->GetParentCell()||!ui||ui->menuMode>0||ui->GetMenuOpen(RE::BSFixedString("LoadingMenu")))return;

    auto at=player->GetPosition();
    auto here=player->GetParentCell();
    std::vector<Snapshot> found;
    auto inspect=[&](RE::TESObjectREFR* ref){
        using Result=RE::BSContainer::ForEachResult;
        if(!ref||ref==player)return Result::kContinue;
        auto obj=ref->GetObjectReference();
        if(!obj||ref->IsDisabled()||ref->IsDeleted()||!ref->GetParentCell()||!ref->Get3D())return Result::kContinue;
        auto cell=ref->GetParentCell();
        if(!cell->IsAttached()||(cell!=here&&(cell->IsInterior()||here->IsInterior()||cell->worldSpace!=here->worldSpace)))return Result::kContinue;
        auto p=visual::center(*ref->Get3D(),*ref);float dist=length({p.x-at.x,p.y-at.y,p.z-at.z});
        if(!std::isfinite(dist)||dist>=radius)return Result::kContinue;
        auto h=ref->GetHandle();if(!h)return Result::kContinue;
        auto rating=classify(obj,ref->extraList.get());
        if(!rating||!loot::allowed(rating->tier,visual::minTier,options.onlyLegendary))return Result::kContinue;
        auto r=*rating;
        Key id=h.get_handle();if(!id)return Result::kContinue;
        auto it=fresh.find(id);
        auto dropped=it==fresh.end()?Clock::now()-10s:it->second;
        if(r.tier==Tier::legendary&&options.sound&&!options.shine&&it!=fresh.end()&&
            Clock::now()-dropped<1s&&sounded.insert(id).second)soundDrop(obj,p);
        found.push_back({h,{id,r.tier,dist,false},r,ref->GetFormID(),dropped});
        return Result::kContinue;
    };
    for(auto& [id,handle]:tracked)if(auto ref=handle.get())inspect(ref.get());
    auto nowTime=Clock::now();
    // Keep bounded nearest set; sort once, avoid a quadratic lookup.
    std::sort(found.begin(),found.end(),[](auto& a,auto& b){
        float pa=.90f*(1-a.candidate.distance/radius)+.10f*static_cast<unsigned>(a.candidate.tier)/5.f;
        float pb=.90f*(1-b.candidate.distance/radius)+.10f*static_cast<unsigned>(b.candidate.tier)/5.f;
        return pa==pb?a.candidate.key<b.candidate.key:pa>pb;
    });
    std::unordered_set<Key> now;
    for(auto& s:found){
        if(!now.insert(s.candidate.key).second)continue;
        if(visual::debugLog&&!reported.contains(s.candidate.key))
            REX::INFO("Loot handle {:08X}: tier {}, score {:.2f}, evidence {:.2f}, distance {:.0f}",s.candidate.key,static_cast<unsigned>(s.rating.tier),s.rating.score,s.rating.coverage,s.candidate.distance);
        snapshot.push_back(s);
        if(snapshot.size()==64)break;
    }
    reported=std::move(now);
    static auto lastLog=std::chrono::steady_clock::time_point{};
    if(visual::debugLog&&nowTime-lastLog>10s){lastLog=nowTime;REX::INFO("Scan summary: {} candidates, {} selected, nearest {:.0f}, {} tracked forms",found.size(),snapshot.size(),snapshot.empty()?-1.f:snapshot.front().candidate.distance,tracked.size());}
}
settings::Values currentSettings;
void applySettings(settings::Values values){
    currentSettings=std::move(values);
    visual::loadConfig(currentSettings);
    options.load(currentSettings);
    visual::shineCompat=options.shine;
    radius=visual::range;
    nextSelection={};
    nextWorld={};
}
void loop(){
    for(;;){
        std::this_thread::sleep_for(16ms);
        if(!active.load()||queued.exchange(true))continue;
        auto tasks=F4SE::GetTaskInterface();
        if(!tasks){queued=false;continue;}
        tasks->AddTask([epoch=generation.load()]{
            struct Reset{~Reset(){queued=false;}} reset;
            if(!active.load()||generation.load()!=epoch)return;

            static auto last=Clock::now(),lastDrop=last-1s,lastConfig=last-2s;
            auto now=Clock::now();float dt=std::clamp(std::chrono::duration<float>(now-last).count(),0.f,.1f);last=now;
            auto ui=RE::UI::GetSingleton();auto player=RE::PlayerCharacter::GetSingleton();
            if(!ui||!player||!player->GetParentCell()||ui->GetMenuOpen(RE::BSFixedString("LoadingMenu"))){
                visual::clear();visual::weaponAnchors.clear();resetTracking();return;
            }
            if(ui->menuMode>0){visual::lateSession.store(false,std::memory_order_release);nextSelection={};lastConfig=now-2s;return;}
            if(now-lastConfig>=1s){
                lastConfig=now;
                auto values=settings::read();
                if(values!=currentSettings){
                    applySettings(std::move(values));
                    deathdrop::loadConfig(currentSettings);
                }
            }
            if(now-lastDrop>=250ms){deathdrop::tick();lastDrop=now;}
            deathdrop::tickLaunches();
            auto currentCell=player->GetParentCell()->GetFormID();
            if(currentCell!=cellID){
                visual::lateSession.store(false);
                nextWorld={};cellID=currentCell;
            }
            static bool displaying=false;
            if(!visual::enabled){
                if(displaying){visual::clear();visual::weaponAnchors.clear();resetTracking();displaying=false;}
                return;
            }
            displaying=true;
            refresh(now);
            static bool idle=false;
            if(!idle||!snapshot.empty())visual::tick(snapshot,dt);
            idle=snapshot.empty();
            if(visual::debugLog){
                static Clock::time_point window=now;
                static double total=0,peak=0;
                static unsigned tasksRun=0;
                double ms=std::chrono::duration<double,std::milli>(Clock::now()-now).count();
                peak=std::max(peak,ms);total+=ms;++tasksRun;
                if(now-window>=10s){
                    REX::INFO("Task time ms: avg {:.3f}, max {:.3f}, samples {}, tracked {}, selected {}",total/tasksRun,peak,tasksRun,tracked.size(),snapshot.size());
                    total=peak=0;tasksRun=0;window=now;
                }
            }
        });
    }
}
void message(F4SE::MessagingInterface::Message* m){
    switch(m->type){
    case F4SE::MessagingInterface::kGameDataReady:
        calibrate();
        events.start();
        deathdrop::registerSink();
        visual::initLights();
        if(!started.exchange(true))std::thread(loop).detach();
        break;
    case F4SE::MessagingInterface::kPreLoadGame:
        active=false;++generation;visual::clear();visual::weaponAnchors.clear();deathdrop::clear();resetTracking();break;
    case F4SE::MessagingInterface::kPostLoadGame:
    case F4SE::MessagingInterface::kNewGame:
        active=false;++generation;
        visual::clear();visual::sweepSavedArts();visual::weaponAnchors.clear();
        applySettings(settings::read());resetTracking();
        deathdrop::begin(currentSettings);active=true;break;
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
    REX::INFO("LootBeams 1.0.0 native runtime initialized");
    return true;
}
