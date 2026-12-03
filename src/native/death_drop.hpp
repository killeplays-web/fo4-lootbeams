#pragma once
#include <RE/Fallout.h>
#include <F4SE/F4SE.h>
#include <atomic>
#include <chrono>
#include <fstream>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <cmath>

namespace lootbeams::deathdrop {
using Clock=std::chrono::steady_clock;
using namespace std::chrono_literals;
inline std::atomic_bool enabled{false};
inline std::atomic_bool session{false};
inline std::atomic_uint64_t epoch{0};
struct Entry { RE::ObjectRefHandle handle; Clock::time_point due; Clock::time_point expires; };
inline std::unordered_map<std::uint32_t,Clock::time_point> dying;
inline std::unordered_map<std::uint32_t,Entry> pending;
inline std::vector<RE::ObjectRefHandle> droppedHandles;
inline std::unordered_map<std::uint32_t,Clock::time_point> processed;
// All maps and inventory operations belong to the F4SE main task thread.
inline void clear(){
    session=false; ++epoch; dying.clear();pending.clear();processed.clear();droppedHandles.clear();
}
inline void loadConfig(){
    bool on=false;
    std::ifstream file("Data/F4SE/Plugins/LootBeams.ini");
    for(std::string line;std::getline(file,line);){
        auto comment=line.find_first_of(";#");
        if(comment!=std::string::npos)line.resize(comment);
        auto eq=line.find('=');
        if(eq==std::string::npos)continue;
        auto key=line.substr(0,eq),value=line.substr(eq+1);
        auto trim=[](std::string& s){auto a=s.find_first_not_of(" \t\r");if(a==std::string::npos){s.clear();return;}s=s.substr(a,s.find_last_not_of(" \t\r")-a+1);};
        trim(key);trim(value);
        if(key=="bDropEnemyWeapons")on=value=="1";
    }
    enabled=on;
    REX::INFO("Enemy weapon drops: {}",on?"enabled (experimental)":"disabled");
}
inline void begin(){clear();loadConfig();session=true;}
struct StackChoice { RE::TESBoundObject* base; std::uint32_t index; std::uint32_t count; };
inline std::optional<StackChoice> choose(RE::Actor& actor,const std::unordered_set<RE::TESBoundObject*>& skipped){
    auto list=actor.inventoryList;
    if(!list)return {};
    RE::BSAutoReadLock lock(list->rwLock);
    for(auto& item:list->data){
        auto base=item.object;
        auto weapon=base?base->As<RE::TESObjectWEAP>():nullptr;
        if(!weapon||skipped.contains(base)||weapon->IsBoundWeapon()||weapon->IsEmbeddedWeapon())continue;
        std::uint32_t index=0;
        for(auto stack=item.stackData.get();stack;stack=stack->nextStack.get(),++index){
            if(stack->GetCount())return StackChoice{base,index,stack->GetCount()};
        }
    }
    return {};
}
inline void drop(RE::Actor& actor){
    // Re-read stack indices after every operation; never hold an inventory lock
    // while calling the engine's mutating RemoveItem routine.
    std::unordered_set<RE::TESBoundObject*> skipped;
    constexpr unsigned cap=32;
    unsigned dropped=0;
    for(unsigned i=0;i<cap;++i){
        if(!actor.IsDead(false)||!actor.inventoryList||actor.IsDeleted()||actor.IsDisabled())break;
        auto c=choose(actor,skipped);
        if(!c)break;
        // Conservative: if ANY copy of this base form is quest-bound, leave
        // all copies of that base on the corpse.
        if(actor.inventoryList->GetQuestItemCount(c->base)>0){skipped.insert(c->base);continue;}
        if(c->count>static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max()))break;
        auto before=actor.GetInventoryObjectCount(c->base);
        if(before<c->count)break;
        RE::TESObjectREFR::RemoveItemData request(c->base,static_cast<std::int32_t>(c->count));
        request.stackData.push_back(c->index);
        request.reason=RE::ITEM_REMOVE_REASON::KDropping;
        // Small radial separation above the corpse, rather than a violent
        // impulse that could send legendary weapons through level geometry.
        auto loc=actor.GetPosition();
        float a=static_cast<float>(dropped)*2.39996323f;
        float r=12.f+4.f*static_cast<float>(dropped%4);
        loc.x+=r*std::cos(a);loc.y+=r*std::sin(a);loc.z+=32.f;
        request.dropLoc=&loc;
        auto result=actor.RemoveItem(request);
        auto after=actor.GetInventoryObjectCount(c->base);
        if(!result||before<after||before-after!=c->count){
            REX::WARN("Death drop stopped: uncertain engine result for {:08X}, before {}, after {}",c->base->GetFormID(),before,after);
            break; // never spawn a replacement or retry an uncertain result
        }
        ++dropped;
        if(droppedHandles.size()<128)droppedHandles.push_back(result);
        REX::INFO("Death drop {:08X}: original stack {} x{}, new handle {:08X}",c->base->GetFormID(),c->index,c->count,result.get_handle());
    }
    if(dropped)REX::INFO("Death drop: {} weapon stacks from {:08X}",dropped,actor.GetFormID());
}
inline void tick(){
    if(!session||!enabled)return;
    auto now=Clock::now();
    std::erase_if(dying,[&](auto& e){return e.second<now;});
    std::erase_if(processed,[&](auto& e){return e.second<now;});
    auto player=RE::PlayerCharacter::GetSingleton();
    if(!player)return;
    unsigned budget=2;
    for(auto it=pending.begin();it!=pending.end();){
        if(it->second.expires<now){it=pending.erase(it);continue;}
        if(it->second.due>now||budget==0){++it;continue;}
        auto ref=it->second.handle.get();
        if(!ref||ref->IsDeleted()||ref->IsDisabled()||!ref->GetParentCell()||!ref->Get3D()){++it;continue;}
        auto actor=ref->As<RE::Actor>();
        if(!actor||actor==player||!actor->IsDead(false)){++it;continue;}
        auto p=actor->GetPosition(),q=player->GetPosition();
        if(std::hypot(p.x-q.x,p.y-q.y,p.z-q.z)>1800.f){++it;continue;}
        auto id=it->first;it=pending.erase(it);
        if(processed.contains(id))continue;
        processed[id]=now+60s;
        --budget;drop(*actor);
    }
}
class Sink final:public RE::BSTEventSink<RE::TESDeathEvent>{
public:
    RE::BSEventNotifyControl ProcessEvent(const RE::TESDeathEvent& event,RE::BSTEventSource<RE::TESDeathEvent>*) override{
        if(!session||!enabled||!event.actorDying)return RE::BSEventNotifyControl::kContinue;
        auto h=event.actorDying->GetHandle();
        if(!h)return RE::BSEventNotifyControl::kContinue;
        bool dead=event.dead;auto e=epoch.load();
        if(auto tasks=F4SE::GetTaskInterface())tasks->AddTask([h,dead,e]()mutable{
            if(!session||!enabled||epoch.load()!=e)return;
            auto ref=h.get();auto player=RE::PlayerCharacter::GetSingleton();
            auto actor=ref?ref->As<RE::Actor>():nullptr;
            if(!actor||!player||actor==player)return;
            auto id=h.get_handle();auto now=Clock::now();
            // Record hostility on the dying phase when possible; never assume
            // that all NPCs killed by the player are enemies.
            bool hostile=actor->GetHostileToActor(player);
            if(!dead){
                if(hostile&&dying.size()<256)dying[id]=now+15s;
                return;
            }
            auto found=dying.find(id);
            if(found!=dying.end()){hostile=hostile||found->second>=now;dying.erase(found);}
            if(!hostile||processed.contains(id)||pending.contains(id)||pending.size()>=128)return;
            pending.emplace(id,Entry{h,now+1s,now+12s});
        });
        return RE::BSEventNotifyControl::kContinue;
    }
};
inline Sink sink;
inline bool registered=false;
inline void registerSink(){
    if(!registered)if(auto source=RE::TESDeathEvent::GetEventSource()){
        source->RegisterSink(&sink);registered=true;
    }
}
}
