#pragma once
#include <RE/Fallout.h>
#include <RE/A/ACTOR_LIFE_STATE.h>
#include <RE/E/ExtraUniqueID.h>
#include <RE/E/ExtraTextDisplayData.h>
#include <RE/P/ProcessLists.h>
#include <RE/T/TESEquipEvent.h>
#include <RE/T/TESRace.h>
#include <array>
#include "lootbeams/settings.hpp"
#include "lootbeams/death_guard.hpp"
#include "weapon_filter.hpp"
#include "native_launch.hpp"
#include "drop_links.hpp"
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
    std::optional<Inventory> sample{};
    const char* waiting = "first sample";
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
    RE::TESFormID world{};
    std::int32_t count{};
    std::uint16_t uid{};
};
inline std::mutex changesMutex;
inline std::array<Change, 256> changes{};
inline std::uint64_t revision = 0;
inline void recordChange(Change change) {
    if (!enabled || !session || !change.actor || !change.base) return;
    std::lock_guard lock(changesMutex);
    changes[revision++ % changes.size()] = change;
}
inline std::uint64_t checkpoint() {
    std::lock_guard lock(changesMutex);
    return revision;
}
inline std::vector<RE::ObjectRefHandle> droppedHandles;
struct Launch {
    RE::ObjectRefHandle handle;
    float x, y;
    Clock::time_point due, expires;
};
inline std::vector<Launch> launches;
inline unsigned impulseStrength = 8;
inline bool armorDrops = true;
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
    armorDrops = settings::number(values, "deathdrops:bDropEnemyArmor", 1, 0, 1) != 0;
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
inline std::string customName(const RE::ExtraDataList* extra) {
    auto text = extra ? extra->GetByType<RE::ExtraTextDisplayData>() : nullptr;
    if (text && (text->customNameLength || *text->ownerInstance == RE::ExtraTextDisplayData::DisplayDataType::kCustomName)) {
        if (auto name = text->displayName.c_str()) return name;
    }
    return {};
}
inline Identity identity(RE::BGSInventoryItem& item, std::uint32_t index, const RE::ExtraDataList* extra) {
    Identity key{attachments(extra), 0, 0, item.IsQuestObject(index), customName(extra)};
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
        using Flag = RE::BGSInventoryItem::Stack::Flag;
        const auto slots = static_cast<std::uint8_t>(static_cast<unsigned>(stack->flags.get()) &
                                                     static_cast<unsigned>(Flag::kSlotMask));
        out.push_back({identity(item, index, stack->extra.get()), stack->GetCount(), stack->IsEquipped(),
                       slots, stack->flags.any(Flag::kTemporary), stack->flags.any(Flag::kEquipStateLocked)});
        if (out.size() > 32) break; // Oversized lists fail reconciliation.
    }
    return out;
}
// Actor::GetCurrentWeapon walks the runtime OMOD instance in Fallout 4. Some
// modded weapons carry placeholder OMODs that can crash inside that engine
// query. LiveHand therefore uses the inventory stack's equipped flag; its
// conservative reconciliation rejects multiple distinct equipped identities.
inline bool creatureInventory(RE::Actor& actor) {
    auto race = actor.race;
    if (!race) return false;
    auto has = [race](const char* name) { return race->HasKeywordString(name); };
    return creatureLoot(has("ActorTypeCreature"), has("ActorTypeBug"),
                        has("ActorTypeNPC") || has("ActorTypeHuman") || has("ActorTypeSuperMutant"),
                        has("ActorTypeRobot") || has("ActorTypeSynth"));
}
inline void observe(RE::Actor& actor, RE::BGSInventoryItem& item, DeathGuard& guard) {
    auto weapon = item.object ? item.object->As<RE::TESObjectWEAP>() : nullptr;
    if (!weapon) return;
    for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get()) {
        if (!stack->IsEquipped() || stack->flags.any(RE::BGSInventoryItem::Stack::Flag::kTemporary)) continue;
        const auto id = weapon->GetFormID();
        auto stacks = readStacks(item);
        guard.equipped.emplace(id, stacks);
        if (!guard.hand && !weapon->IsThrownWeapon() && !weapon->IsBoundWeapon() &&
            !weapon->IsEmbeddedWeapon()) {
            guard.hand = LiveHand{id, stacks};
        }
        break;
    }
}
inline void rememberEquipped(RE::Actor& actor, DeathGuard& guard) {
    auto list = actor.inventoryList;
    if (!list) return;
    RE::BSAutoReadLock lock(list->rwLock);
    for (auto& item : list->data) observe(actor, item, guard);
}
// The dying event is synchronous, but may run under an engine lock.
// Never wait for the inventory lock in this callback.
inline DeathGuard captureDying(RE::Actor& actor) {
    DeathGuard guard;
    auto list = actor.inventoryList;
    guard.since = checkpoint();
    if (!list || !list->rwLock.try_lock_read()) return guard;
    struct Unlock {
        decltype(list->rwLock)& lock;
        ~Unlock() { lock.unlock_read(); }
    } unlock{list->rwLock};
    for (auto& item : list->data) observe(actor, item, guard);
    guard.observed = true;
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
        guard.since = start;
        guard.observed = true;
        rememberEquipped(*actor, guard);
        live.insert_or_assign(id, Dying{now + 1500ms, std::move(guard)});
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
inline Inventory snapshotLoot(RE::Actor& actor) {
    Inventory out;
    auto list = actor.inventoryList;
    if (!list) return out;
    RE::BSAutoReadLock lock(list->rwLock);
    for (auto& item : list->data) {
        auto base = item.object;
        if (base && (base->As<RE::TESObjectWEAP>() || base->As<RE::TESObjectARMO>()))
            out.emplace(base->GetFormID(), readStacks(item));
    }
    return out;
}
inline bool sameInstance(const RE::ExtraDataList* extra, const Identity& key) {
    if (attachments(extra) != key.mods || customName(extra) != key.customName) return false;
    if (!key.unique) return true;
    auto uid = extra ? extra->GetByType<RE::ExtraUniqueID>() : nullptr;
    return uid && uid->baseID == key.owner && uid->uniqueID == key.unique;
}
struct Ledger {
    Inventory expected;
    Inventory stable;
    std::unordered_set<std::uint32_t> blocked;
    Inventory confirmed;
    std::unordered_set<std::uint32_t> uncertain;
    std::unordered_map<std::uint32_t, std::unordered_set<std::uint16_t>> transfers;
    bool powerArmor{};
    std::unordered_set<std::uint32_t> diagnosed;
};
inline bool reconcile(RE::Actor& actor, const DeathGuard& guard, Ledger& ledger) {
    std::vector<Change> events;
    {
        std::lock_guard lock(changesMutex);
        if (revision - guard.since > changes.size()) return false;
        for (auto i = guard.since; i < revision; ++i) {
            auto event = changes[i % changes.size()];
            if (event.actor == actor.GetFormID()) events.push_back(event);
        }
    }
    // Registration can precede our event window. Walk the native list as
    // well, but require a reciprocal owner, a single item and an exact debit.
    std::unordered_set<std::uint32_t> verified;
    auto corpse = actor.GetHandle();
    for (auto h : links::snapshot(actor)) {
        auto ref = h.get();
        if (!ref || ref->IsDeleted() || ref->IsDisabled() || !ref->GetParentCell() ||
            !ref->GetObjectReference() || links::owner(*ref) != corpse || !links::single(*ref)) continue;
        auto base = ref->GetObjectReference()->GetFormID();
        auto prev = guard.equipped.find(base);
        if (prev == guard.equipped.end()) continue;
        auto id = ref->GetFormID();
        if (verified.contains(id)) continue;
        for (const auto& stack : prev->second) {
            if (!stack.equipped || stack.temporary || !sameInstance(ref->extraList.get(), stack.key) ||
                !worldMatch(prev->second, ledger.stable[base], stack.key)) continue;
            bool conflict = std::any_of(events.begin(), events.end(), [&](const Change& e) {
                return e.world == id && (e.base != base || (e.count != 1 && e.count != -1) ||
                                        (e.uid && e.uid != stack.key.unique));
            });
            if (conflict || total(ledger.confirmed[base], stack.key)) {
                ledger.uncertain.insert(base);
                break;
            }
            verified.insert(id);
            ledger.confirmed[base].push_back(stack);
            REX::INFO("Death {:08X} verified native weapon {:08X} world {:08X}", actor.GetFormID(), base, id);
            break;
        }
        if (!verified.contains(id)) ledger.uncertain.insert(base);
    }
    for (auto e : events) {
        if (!e.world || e.equip) {
            if (!e.equip && e.uid) ledger.transfers[e.base].insert(e.uid);
            else ledger.blocked.insert(e.base);
            continue;
        }
        if (verified.contains(e.world)) continue;
        ledger.uncertain.insert(e.base);
        if (!guard.equipped.contains(e.base)) ledger.blocked.insert(e.base);
    }
    return true;
}
struct StackChoice {
    RE::TESBoundObject* base;
    std::uint32_t index, count;
    Stack stack;
};
inline std::optional<StackChoice> choose(RE::Actor& actor, const DeathGuard& guard, Ledger& ledger) {
    auto list = actor.inventoryList;
    if (!list) return {};
    RE::BSAutoReadLock lock(list->rwLock);
    for (auto& item : list->data) {
        auto base = item.object;
        if (!base) continue;
        auto id = base->GetFormID();
        auto expected = ledger.expected.find(id);
        if (expected == ledger.expected.end() || ledger.blocked.contains(id)) continue;
        auto weapon = base->As<RE::TESObjectWEAP>();
        auto armor = base->As<RE::TESObjectARMO>();
        if (!weapon && !armor) continue;
        if (armor && (!armorDrops || ledger.powerArmor || !armor->GetPlayable(nullptr) || armor->modelArray.empty() ||
            !armor->GetFullName() || !*armor->GetFullName() ||
            armor->HasKeywordString("ArmorTypePower") || armor->HasKeywordString("PowerArmor") ||
            armor->HasKeywordString("PowerArmorFrame"))) continue;
        auto now = readStacks(item);
        if (!readable(now) || now != expected->second) continue;
        const Stacks empty;
        auto prev = guard.equipped.find(id);
        const auto& prior = prev == guard.equipped.end() ? empty : prev->second;
        std::uint32_t index = 0;
        for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get(), ++index) {
            const auto& row = now[index];
            auto moved = ledger.transfers.find(id);
            const bool transferred = moved != ledger.transfers.end() &&
                                     (!row.key.unique || moved->second.contains(row.key.unique));
            auto extra = stack->extra.get();
            const char* skip = row.temporary ? "temporary menu row" : row.locked ? "equip lock" :
                               row.key.quest ? "quest" : transferred ? "transfer" :
                               (armor ? !legendary(extra) : !weaponfilter::eligible(*weapon, extra, true)) ?
                                   "filter" : nullptr;
            const bool confirmed = !ledger.uncertain.contains(id) && total(ledger.confirmed[id], row.key) > 0;
            const bool settled = guard.observed && !ledger.uncertain.contains(id) && moved == ledger.transfers.end();
            auto count = skip ? 0u : availableLoot(row, now, prior, armor != nullptr, confirmed, settled, ledger.stable.at(id));
            if (weapon && !count && ledger.diagnosed.insert(id).second) {
                REX::INFO("Death {:08X} retained weapon {:08X} stack {} reason {} equipped {} prior {} stable {} settled {}",
                          actor.GetFormID(),id,index,skip ? skip : "hand guard",row.equipped,
                          total(prior,row.key),total(ledger.stable.at(id),row.key),settled);
            }
            // Both QuickLoot and ContainerMenu expose one copy per linked handle.
            if (count) return StackChoice{base, index, weapon ? 1u : count, row};
        }
    }
    return {};
}
inline void drop(RE::Actor& actor, DeathGuard guard, Inventory stable) {
    Ledger ledger{};
    ledger.stable = std::move(stable);
    ledger.expected = ledger.stable;
    ledger.powerArmor = RE::PowerArmor::ActorInPowerArmor(actor);
    if (!reconcile(actor, guard, ledger)) {
        REX::WARN("Death {:08X}: change history overflow, preserving inventory", actor.GetFormID());
        return;
    }
    REX::INFO("Death {:08X}: {} equipped bases, {} blocked bases, {} UID transfer groups, power armor {}",
              actor.GetFormID(), guard.equipped.size(), ledger.blocked.size(), ledger.transfers.size(), ledger.powerArmor);
    // Re-read stack indices after every operation; never hold the inventory
    // lock while calling the engine's indexed removal routine.
    constexpr unsigned cap = 32;
    unsigned dropped = 0;
    for (unsigned i = 0; i < cap; ++i) {
        if (!actor.IsDead(false) || !actor.inventoryList || actor.IsDeleted() || actor.IsDisabled()) {
            break;
        }
        auto c = choose(actor, guard, ledger);
        if (!c) {
            break;
        }
        auto before = actor.GetInventoryObjectCount(c->base);
        if (before < c->count || currentStacks(actor, c->base->GetFormID()) != ledger.expected.at(c->base->GetFormID())) {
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
            !sameInstance(world->extraList.get(), c->stack.key)) {
            REX::WARN("Drop {:08X}: base or OMOD preservation unconfirmed, stopping without retry",
                      c->base->GetFormID());
            break;
        }
        auto id = c->base->GetFormID();
        auto remaining = currentStacks(actor, id);
        if (!debited(ledger.expected.at(id), c->index, c->count, remaining)) {
            REX::WARN("Death {:08X}: unexpected instance debit {:08X}, stopping", actor.GetFormID(), id);
            break;
        }
        if (c->base->As<RE::TESObjectWEAP>()) {
            if (!links::single(*world)) {
                REX::WARN("Death {:08X}: unexpected world stack {:08X}, stopping without retry",
                          actor.GetFormID(), world->GetFormID());
                break;
            }
            // Never spawn or subtract a replacement on failure. A rejected
            // link simply leaves the original drop accessible in the world.
            if (links::attach(actor, *world)) {
                REX::INFO("Death {:08X} linked weapon {:08X} world {:08X}", actor.GetFormID(), id, world->GetFormID());
            } else {
                REX::WARN("Death {:08X} unlinked weapon {:08X} world {:08X}", actor.GetFormID(), id, world->GetFormID());
            }
        }
        ledger.expected[id] = std::move(remaining);
        REX::INFO("Death {:08X} {} {:08X} UID {} OMODs {} inventory {} -> {} world {:08X}",
                  actor.GetFormID(), c->base->As<RE::TESObjectARMO>() ? "legendary armor" : "weapon",
                  id, c->stack.key.unique, c->stack.key.mods.size(), before, after, world->GetFormID());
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
        REX::INFO("Death drop: {} loot stacks from {:08X}", dropped, actor.GetFormID());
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
            REX::WARN("Death {:08X}: expired waiting for {}", it->first, it->second.waiting);
            it = pending.erase(it);
            continue;
        }
        if (it->second.due > now || budget == 0) {
            ++it;
            continue;
        }
        it->second.waiting = "loaded corpse 3D";
        auto ref = it->second.handle.get();
        if (!ref || ref->IsDeleted() || ref->IsDisabled() || !ref->GetParentCell() || !ref->Get3D()) {
            ++it;
            continue;
        }
        it->second.waiting = "confirmed death";
        auto actor = ref->As<RE::Actor>();
        if (!actor || actor == player || !actor->IsDead(false)) {
            ++it;
            continue;
        }
        auto p = actor->GetPosition(), q = player->GetPosition();
        it->second.waiting = "nearby attached cell";
        auto cell = actor->GetParentCell();
        auto here = player->GetParentCell();
        if (!here || !cell->IsAttached() || (cell != here && (cell->IsInterior() || here->IsInterior() ||
            cell->worldSpace != here->worldSpace)) ||
            std::hypot(p.x - q.x, p.y - q.y, p.z - q.z) > 4096.f) {
            ++it;
            continue;
        }
        --budget;
        it->second.waiting = "stable inventory";
        if (!actor->inventoryList) { ++it; continue; }
        auto current = snapshotLoot(*actor);
        if (!it->second.sample || *it->second.sample != current) {
            it->second.sample = std::move(current);
            it->second.due = now + 250ms;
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
        drop(*actor, std::move(guard), std::move(current));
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
                            state.guard = snapshot.observed ? std::move(snapshot) : takeLive(id, now);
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
                if ((!hostile && !guard.observed) || processed.contains(id) || pending.contains(id) ||
                    pending.size() >= 128) {
                    return;
                }
                rememberEquipped(*actor, guard);
                if (!guard.observed) guard.since = checkpoint();
                pending.emplace(id, Entry{h, now + 1s, now + 60s, std::move(guard)});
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
