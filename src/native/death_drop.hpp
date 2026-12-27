#pragma once
#include <RE/Fallout.h>
#include <RE/A/ACTOR_LIFE_STATE.h>
#include <RE/E/ExtraUniqueID.h>
#include <RE/P/ProcessLists.h>
#include <RE/T/TESEquipEvent.h>
#include <RE/T/TESRace.h>
#include <array>
#include "lootbeams/settings.hpp"
#include "lootbeams/death_guard.hpp"
#include "weapon_filter.hpp"
#include "native_launch.hpp"
#include <F4SE/F4SE.h>
#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <cmath>

namespace lootbeams::deathdrop {
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
inline std::atomic_bool enabled{false};
inline std::atomic_bool session{false};
inline std::atomic_uint64_t epoch{0};
struct Entry {
    RE::ObjectRefHandle handle;
    Clock::time_point due;
    Clock::time_point expires;
    DeathGuard guard;
};
struct Dying {
    Clock::time_point expires;
    DeathGuard guard;
};
// One short-lived observation per nearby hostile, keyed by the generation-bearing handle.
inline std::unordered_map<std::uint32_t, Dying> live, dying;
inline std::size_t cursor = 0;
inline std::unordered_map<std::uint32_t, Entry> pending;
// Transfers to another container (including QuickLoot) must not be mistaken
// for a vanilla world drop. Event callbacks record only IDs, even off-thread.
struct Change {
    RE::TESFormID actor, base;
    bool equip;
};
inline std::mutex changesMutex;
inline std::array<Change, 256> changes{};
inline std::uint64_t revision = 0;
inline void recordChange(Change change) {
    if (!enabled || !session || !change.actor || !change.base) return;
    std::lock_guard lock(changesMutex);
    changes[revision++ % changes.size()] = change;
}
inline void checkChanges(RE::TESFormID actor, DeathGuard& guard) {
    if (!guard.hand && !guard.creatureRevision) return;
    const auto start = guard.hand ? guard.hand->revision : *guard.creatureRevision;
    std::vector<RE::TESFormID> equips;
    {
        std::lock_guard lock(changesMutex);
        if (revision - start > changes.size()) {
            guard.identified = guard.creature = false;
            return;
        }
        for (auto i = start; i < revision; ++i) {
            const auto& change = changes[i % changes.size()];
            if (change.actor != actor) continue;
            if (change.equip) equips.push_back(change.base);
            else if (guard.hand && change.base == guard.hand->base) guard.conflict = true;
            else if (guard.creature) guard.reserved.insert(change.base);
        }
    }
    for (auto id : equips) {
        auto weapon = RE::TESForm::GetFormByID<RE::TESObjectWEAP>(id);
        if (weapon && !weapon->IsThrownWeapon() && !weapon->IsBoundWeapon() && !weapon->IsEmbeddedWeapon()) {
            guard.reserved.insert(id);
            guard.conflict = true;
        }
    }
}
inline std::vector<RE::ObjectRefHandle> droppedHandles;
struct Launch {
    RE::ObjectRefHandle handle;
    float x, y;
    Clock::time_point due, expires;
};
inline std::vector<Launch> launches;
inline unsigned impulseStrength = 8;
inline void tickLaunches() {
    if (!session || !enabled || launches.empty()) {
        return;
    }
    auto now = Clock::now();
    unsigned budget = 4;
    for (auto it = launches.begin(); it != launches.end();) {
        if (now >= it->expires) {
            REX::WARN("Death drop impulse {:08X}: timed out waiting for safe physics body",
                      it->handle.get_handle());
            it = launches.erase(it);
            continue;
        }
        if (now < it->due || !budget) {
            ++it;
            continue;
        }
        auto ref = it->handle.get();
        if (!ref || ref->IsDeleted() || ref->IsDisabled() || !ref->GetParentCell()) {
            it = launches.erase(it);
            continue;
        }
        --budget;
        auto result = nativeLaunch(*ref, it->x, it->y, impulseStrength);
        if (result == LaunchResult::retry) {
            it->due = now + 50ms;
            ++it;
            continue;
        }
        REX::INFO("Death drop impulse {:08X}: {} ({})", it->handle.get_handle(),
                  result == LaunchResult::applied       ? "applied"
                  : result == LaunchResult::unconfirmed ? "unconfirmed"
                                                        : "skipped",
                  launchReason);
        it = launches.erase(it);
    }
}
inline std::unordered_map<std::uint32_t, Clock::time_point> processed;
// All maps and inventory operations belong to the F4SE main task thread.
inline void clear() {
    session = false;
    ++epoch;
    live.clear();
    cursor = 0;
    dying.clear();
    pending.clear();
    processed.clear();
    droppedHandles.clear();
    launches.clear();
}
inline void loadConfig(const settings::Values& values) {
    impulseStrength = settings::number(values, "deathdrops:iDropImpulse", 8, 0, 20);
    bool on = settings::number(values, "deathdrops:bDropEnemyWeapons", 0, 0, 1) != 0;
    if (enabled.exchange(on) != on) {
        ++epoch;
        live.clear();
        cursor = 0;
        dying.clear();
        pending.clear();
        launches.clear();
    }
    if (!impulseStrength) {
        launches.clear();
    }
    REX::INFO("Enemy weapon drops: {}", on ? "enabled (experimental)" : "disabled");
}
inline void begin(const settings::Values& values) {
    clear();
    loadConfig(values);
    session = true;
}
inline std::vector<std::uint32_t> attachments(const RE::ExtraDataList* extra) {
    std::vector<std::uint32_t> ids;
    if (extra) {
        if (auto mods = extra->GetByType<RE::BGSObjectInstanceExtra>(); mods && mods->values) {
            for (auto& entry : mods->GetIndexData()) {
                if (!entry.disabled) {
                    ids.push_back(entry.objectID);
                }
            }
        }
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}
inline Identity identity(RE::BGSInventoryItem& item, std::uint32_t index, const RE::ExtraDataList* extra) {
    Identity key{attachments(extra), 0, 0, item.IsQuestObject(index)};
    if (extra) {
        if (auto unique = extra->GetByType<RE::ExtraUniqueID>()) {
            key.owner = unique->baseID;
            key.unique = unique->uniqueID;
        }
    }
    return key;
}
// Caller holds the inventory read lock. Preserve linked-list order for this read only.
inline Stacks readStacks(RE::BGSInventoryItem& item) {
    Stacks out;
    std::uint32_t index = 0;
    for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get(), ++index) {
        out.push_back({identity(item, index, stack->extra.get()), stack->GetCount(), stack->IsEquipped()});
        if (out.size() > 32) break; // Oversized lists fail reconciliation.
    }
    return out;
}
// Match the engine's equipped instance to inventory identity while the read lock is held.
inline void identifyHand(RE::Actor& actor, RE::BGSInventoryItem& item, LiveHand& hand) {
    RE::BGSEquipIndex slot{};
    slot.index = 0;
    using GetCurrentWeapon = RE::BGSObjectInstance (RE::Actor::*)(RE::BGSEquipIndex);
    REL::Relocation<GetCurrentWeapon> getCurrentWeapon{REL::ID(2231092)};
    auto equipped = getCurrentWeapon(&actor, slot);
    if (!equipped.object || equipped.object != item.object || !equipped.instanceData) return;
    std::optional<Identity> match;
    std::uint32_t index = 0;
    for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get(), ++index) {
        auto extra = stack->extra.get();
        if (!extra) continue;
        auto data = extra->GetByType<RE::ExtraInstanceData>();
        if (!data || data->data.get() != equipped.instanceData.get()) continue;
        auto key = identity(item, index, extra);
        if (match && *match != key) return;
        match = std::move(key);
    }
    hand.actual = std::move(match);
}
inline bool creatureInventory(RE::Actor& actor) {
    auto race = actor.race;
    if (!race) return false;
    auto has = [race](const char* name) { return race->HasKeywordString(name); };
    return creatureLoot(has("ActorTypeCreature"), has("ActorTypeBug"),
                        has("ActorTypeNPC") || has("ActorTypeHuman") || has("ActorTypeSuperMutant"),
                        has("ActorTypeRobot") || has("ActorTypeSynth"));
}
inline void rememberEquipped(RE::Actor& actor, DeathGuard& guard, bool alive = false) {
    auto list = actor.inventoryList;
    if (!list) return;
    RE::BSAutoReadLock lock(list->rwLock);
    for (auto& item : list->data) {
        auto weapon = item.object ? item.object->As<RE::TESObjectWEAP>() : nullptr;
        if (!weapon) continue;
        std::uint32_t index = 0;
        for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get(), ++index) {
            if (!stack->IsEquipped()) continue;
            const bool primary = !weapon->IsThrownWeapon() && !weapon->IsBoundWeapon() &&
                                 !weapon->IsEmbeddedWeapon();
            const auto id = weapon->GetFormID();
            if (alive && primary && !guard.hand) {
                guard.hand = LiveHand{id, readStacks(item)};
                identifyHand(actor, item, *guard.hand);
            }
            guard.remember(id, primary);
            if (primary && guard.hand && !guard.conflict) {
                if (!hasEquipped(guard.hand->before, identity(item, index, stack->extra.get()))) {
                    guard.conflict = true;
                }
            }
        }
    }
}
// The dying event is synchronous, but may run under an engine lock.
// Never wait for the inventory lock in this callback.
inline DeathGuard captureDying(RE::Actor& actor) {
    DeathGuard guard;
    auto list = actor.inventoryList;
    if (!list || !list->rwLock.try_lock_read()) return guard;
    struct Unlock {
        decltype(list->rwLock)& lock;
        ~Unlock() { lock.unlock_read(); }
    } unlock{list->rwLock};
    for (auto& item : list->data) {
        auto weapon = item.object ? item.object->As<RE::TESObjectWEAP>() : nullptr;
        if (!weapon) continue;
        for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get()) {
            if (!stack->IsEquipped()) continue;
            const bool primary = !weapon->IsThrownWeapon() && !weapon->IsBoundWeapon() &&
                                 !weapon->IsEmbeddedWeapon();
            const auto id = weapon->GetFormID();
            if (primary && !guard.hand) {
                guard.hand = LiveHand{id, readStacks(item)};
                identifyHand(actor, item, *guard.hand);
            }
            guard.remember(id, primary);
        }
    }
    if (guard.hand) {
        std::lock_guard lock(changesMutex);
        guard.hand->revision = revision;
    }
    return guard;
}
inline void sampleLiving(RE::PlayerCharacter& player, Clock::time_point now) {
    std::erase_if(live, [&](auto& e) { return e.second.expires < now; });
    auto processes = RE::ProcessLists::GetSingleton();
    if (!processes) return;
    auto& handles = processes->highActorHandles;
    const auto origin = player.GetPosition();
    std::uint64_t start;
    {
        std::lock_guard lock(changesMutex);
        start = revision;
    }
    unsigned budget = 24;
    for (std::size_t n = 0; n < handles.size() && budget; ++n) {
        if (cursor >= handles.size()) cursor = 0;
        auto handle = handles[cursor++];
        auto actor = handle.get();
        if (!actor || actor.get() == &player || actor->IsDeleted() || actor->IsDisabled() ||
            actor->lifeState != static_cast<unsigned>(RE::ACTOR_LIFE_STATE::kAlive) ||
            !actor->inventoryList || !actor->Get3D()) continue;
        const auto id = handle.get_handle();
        if (dying.contains(id) || pending.contains(id) || processed.contains(id)) continue;
        auto pos = actor->GetPosition();
        if (std::hypot(pos.x - origin.x, pos.y - origin.y, pos.z - origin.z) > 2400.f ||
            !actor->GetHostileToActor(&player)) continue;
        --budget;
        DeathGuard guard;
        rememberEquipped(*actor, guard, true);
        if (guard.hand || creatureInventory(*actor)) {
            if (guard.hand) guard.hand->revision = start;
            else guard.creatureRevision = start;
            live.insert_or_assign(id, Dying{now + 1500ms, std::move(guard)});
        } else {
            live.erase(id);
        }
    }
}
inline DeathGuard takeLive(std::uint32_t id, Clock::time_point now) {
    auto node = live.extract(id);
    if (!node.empty() && node.mapped().expires >= now) return std::move(node.mapped().guard);
    return {};
}
inline Stacks currentStacks(RE::Actor& actor, std::uint32_t base) {
    auto list = actor.inventoryList;
    if (!list) return {};
    RE::BSAutoReadLock lock(list->rwLock);
    for (auto& item : list->data) {
        if (item.object && item.object->GetFormID() == base) return readStacks(item);
    }
    return {};
}
struct StackChoice {
    RE::TESBoundObject* base;
    std::uint32_t index;
    std::uint32_t count;
    Stack stack;
    bool planned;
};
inline unsigned excludedDropLogs = 0;
inline std::optional<StackChoice> choose(RE::Actor& actor, const DeathGuard& guard,
                                         std::optional<SparePlan>& plan) {
    auto list = actor.inventoryList;
    if (!list) {
        return {};
    }
    RE::BSAutoReadLock lock(list->rwLock);
    for (auto& item : list->data) {
        auto base = item.object;
        auto weapon = base ? base->As<RE::TESObjectWEAP>() : nullptr;
        if (!weapon) {
            continue;
        }
        const bool planned = plan && guard.hand && base->GetFormID() == guard.hand->base;
        Stacks stacks;
        if (planned) {
            stacks = readStacks(item);
            if (!plan->matches(stacks)) continue;
            plan->expected = stacks;
        } else if (!guard.allows(base->GetFormID(), false)) {
            continue;
        }
        std::uint32_t index = 0;
        for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get(), ++index) {
            auto count = stack->GetCount();
            if (stack->flags.any(RE::BGSInventoryItem::Stack::Flag::kEquipStateLocked)) continue;
            if (planned) {
                if (index >= stacks.size()) break;
                count = plan->available(stacks[index]);
            } else if (stack->IsEquipped() || item.IsQuestObject(index)) {
                continue;
            }
            if (!count || count > 32767) continue;
            if (weaponfilter::eligible(*weapon, stack->extra.get(), true)) {
                auto chosen = planned ? stacks[index]
                                      : Stack{identity(item, index, stack->extra.get()), count, false};
                return StackChoice{base, index, count, std::move(chosen), planned};
            }
            if (excludedDropLogs++ < 60) {
                REX::INFO("Death drop filtered {:08X} on actor {:08X}: non-loot or non-droppable weapon",
                          base->GetFormID(), actor.GetFormID());
            }
        }
    }
    return {};
}
inline void drop(RE::Actor& actor, DeathGuard guard) {
    rememberEquipped(actor, guard);
    guard.creature = creatureInventory(actor);
    checkChanges(actor.GetFormID(), guard);
    if (!guard.canDrop()) {
        REX::WARN("Death drop {:08X}: no equipped identity confirmed; protecting equipped/reserved bases "
                  "and processing independent inventory stacks",
                  actor.GetFormID());
    }
    for (auto id : guard.reserved) {
        if (!guard.hand || guard.hand->base != id || guard.conflict) {
            REX::INFO("Death drop {:08X}: reserved entire base {:08X} for the game", actor.GetFormID(), id);
        }
    }
    std::optional<SparePlan> plan;
    if (guard.hand && !guard.conflict && !guard.creature) {
        auto& hand = *guard.hand;
        plan = hand.reconcile(currentStacks(actor, hand.base));
        REX::INFO("Death drop {:08X}: base {:08X}, {}", actor.GetFormID(), hand.base,
                  !plan ? "uncertain stacks, skipping base" :
                  plan->keep ? "reserve one copy" : "one copy already removed");
    }
    // Re-read stack indices after every operation; never hold the inventory
    // lock while calling the engine's indexed removal routine.
    constexpr unsigned cap = 32;
    unsigned dropped = 0;
    for (unsigned i = 0; i < cap; ++i) {
        if (!actor.IsDead(false) || !actor.inventoryList || actor.IsDeleted() || actor.IsDisabled()) {
            break;
        }
        auto c = choose(actor, guard, plan);
        if (!c) {
            break;
        }
        auto before = actor.GetInventoryObjectCount(c->base);
        if (before < c->count) {
            break;
        }
        // Small radial separation above the corpse, rather than a violent
        // impulse that could send legendary weapons through level geometry.
        auto loc = actor.GetPosition();
        float a = static_cast<float>(dropped) * 2.39996323f;
        float r = 18.f + 5.f * static_cast<float>(dropped % 4);
        auto body = actor.Get3D();
        if (body && std::isfinite(body->worldBound.center.z) &&
            std::abs(body->worldBound.center.z - loc.z) < 100.f) {
            loc.z = std::max(loc.z, body->worldBound.center.z);
        }
        loc.x += r * std::cos(a);
        loc.y += r * std::sin(a);
        loc.z += 48.f;
        RE::NiPoint3 rotation{};
        // AE 1.11.240 DropObject constructs a fresh request with no stack IDs.
        // Call the same virtual RemoveItem with the exact index and partial count.
        RE::TESObjectREFR::RemoveItemData request(c->base, static_cast<std::int32_t>(c->count));
        request.stackData.push_back(c->index);
        request.reason = RE::ITEM_REMOVE_REASON::KDropping;
        request.dropLoc = &loc;
        request.rotate = &rotation;
        auto result = actor.RemoveItem(request);
        auto after = actor.GetInventoryObjectCount(c->base);
        if (!result || before < after || before - after != c->count) {
            REX::WARN("Death drop stopped: uncertain engine result for {:08X}, before {}, after {}",
                      c->base->GetFormID(), before, after);
            break; // never spawn a replacement or retry an uncertain result
        }
        auto world = result.get();
        if (!world || world->GetObjectReference() != c->base ||
            attachments(world->extraList.get()) != c->stack.key.mods) {
            REX::WARN("Drop {:08X}: base or OMOD preservation unconfirmed, stopping without retry",
                      c->base->GetFormID());
            break;
        }
        if (c->planned && (!plan->consume(c->stack, c->count) ||
                           !plan->matches(currentStacks(actor, c->base->GetFormID())))) {
            REX::WARN("Death drop stopped: unexpected remaining stacks for {:08X}", c->base->GetFormID());
            break;
        }
        REX::INFO("Drop {:08X}: base and {} active OMODs match inventory stack",
                  c->base->GetFormID(), c->stack.key.mods.size());
        ++dropped;
        if (droppedHandles.size() < 128) {
            droppedHandles.push_back(result);
        }
        if (impulseStrength && launches.size() < 128) {
            auto now = Clock::now();
            launches.push_back({result, .24f * std::cos(a), .24f * std::sin(a), now + 50ms, now + 1500ms});
        }
        REX::INFO("Death drop {:08X}: RemoveItem spare stack {} x{}, new handle {:08X}",
                  c->base->GetFormID(), c->index, c->count,
                  result.get_handle());
    }
    if (dropped) {
        REX::INFO("Death drop: {} weapon stacks from {:08X}", dropped, actor.GetFormID());
    }
}
inline void tick() {
    if (!session || !enabled) {
        return;
    }
    auto now = Clock::now();
    std::erase_if(dying, [&](auto& e) { return e.second.expires < now; });
    std::erase_if(processed, [&](auto& e) { return e.second < now; });
    auto player = RE::PlayerCharacter::GetSingleton();
    if (!player) {
        return;
    }
    sampleLiving(*player, now);
    unsigned budget = 2;
    for (auto it = pending.begin(); it != pending.end();) {
        if (it->second.expires < now) {
            it = pending.erase(it);
            continue;
        }
        if (it->second.due > now || budget == 0) {
            ++it;
            continue;
        }
        auto ref = it->second.handle.get();
        if (!ref || ref->IsDeleted() || ref->IsDisabled() || !ref->GetParentCell() || !ref->Get3D()) {
            ++it;
            continue;
        }
        auto actor = ref->As<RE::Actor>();
        if (!actor || actor == player || !actor->IsDead(false)) {
            ++it;
            continue;
        }
        auto p = actor->GetPosition(), q = player->GetPosition();
        if (std::hypot(p.x - q.x, p.y - q.y, p.z - q.z) > 1800.f) {
            ++it;
            continue;
        }
        auto id = it->first;
        auto guard = std::move(it->second.guard);
        it = pending.erase(it);
        if (processed.contains(id)) {
            continue;
        }
        processed[id] = now + 60s;
        --budget;
        drop(*actor, std::move(guard));
    }
}
class Sink final : public RE::BSTEventSink<RE::TESDeathEvent> {
  public:
    RE::BSEventNotifyControl ProcessEvent(const RE::TESDeathEvent& event,
                                          RE::BSTEventSource<RE::TESDeathEvent>*) override {
        if (!session || !enabled || !event.actorDying) {
            return RE::BSEventNotifyControl::kContinue;
        }
        auto h = event.actorDying->GetHandle();
        if (!h) {
            return RE::BSEventNotifyControl::kContinue;
        }
        bool dead = event.dead;
        auto e = epoch.load();
        DeathGuard snapshot;
        if (!dead) {
            if (auto actor = event.actorDying->As<RE::Actor>()) snapshot = captureDying(*actor);
        }
        if (auto tasks = F4SE::GetTaskInterface()) {
            tasks->AddTask([h, dead, e, snapshot = std::move(snapshot)]() mutable {
                if (!session || !enabled || epoch.load() != e) {
                    return;
                }
                auto ref = h.get();
                auto player = RE::PlayerCharacter::GetSingleton();
                auto actor = ref ? ref->As<RE::Actor>() : nullptr;
                if (!actor || !player || actor == player) {
                    return;
                }
                auto id = h.get_handle();
                auto now = Clock::now();
                // Record hostility on the dying phase when possible; never assume
                // that all NPCs killed by the player are enemies.
                bool hostile = actor->GetHostileToActor(player);
                if (!dead) {
                    auto observed = live.find(id);
                    bool recentEnemy = observed != live.end() && observed->second.expires >= now;
                    if ((hostile || recentEnemy) && (dying.size() < 256 || dying.contains(id))) {
                        auto& state = dying[id];
                        if (state.expires < now) {
                            state.guard = snapshot.hand ? std::move(snapshot) : takeLive(id, now);
                        }
                        state.expires = now + 15s;
                        rememberEquipped(*actor, state.guard);
                    }
                    return;
                }
                auto guard = takeLive(id, now);
                auto found = dying.find(id);
                if (found != dying.end()) {
                    if (found->second.expires >= now) {
                        hostile = true;
                        guard = std::move(found->second.guard);
                    }
                    dying.erase(found);
                }
                if ((!hostile && !guard.hand && !guard.creatureRevision) || processed.contains(id) || pending.contains(id) ||
                    pending.size() >= 128) {
                    return;
                }
                rememberEquipped(*actor, guard);
                pending.emplace(id, Entry{h, now + 1s, now + 12s, std::move(guard)});
            });
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};
inline Sink sink;
class EquipSink final : public RE::BSTEventSink<RE::TESEquipEvent> {
  public:
    RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent& event,
                                          RE::BSTEventSource<RE::TESEquipEvent>*) override {
        if (event.equipped && event.actor) recordChange({event.actor->GetFormID(), event.baseObject, true});
        return RE::BSEventNotifyControl::kContinue;
    }
};
inline EquipSink equipSink;
inline bool registered = false;
inline void registerSink() {
    if (!registered) {
        if (auto source = RE::TESDeathEvent::GetEventSource()) {
            source->RegisterSink(&sink);
            if (auto equip = RE::TESEquipEvent::GetEventSource()) equip->RegisterSink(&equipSink);
            registered = true;
        }
    }
}
} // namespace lootbeams::deathdrop
