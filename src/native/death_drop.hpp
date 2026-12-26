#pragma once
#include <RE/Fallout.h>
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
inline std::unordered_map<std::uint32_t, Dying> dying;
inline std::unordered_map<std::uint32_t, Entry> pending;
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
struct StackChoice {
    RE::TESBoundObject* base;
    std::uint32_t index;
    std::uint32_t count;
    std::vector<std::uint32_t> mods;
    RE::TBO_InstanceData* instanceData;
};
// Run only on the task thread, before any inventory mutation. A grenade
// by itself does not tell us which gun the game detached from the hand.
inline void rememberEquipped(RE::Actor& actor, DeathGuard& guard) {
    auto list = actor.inventoryList;
    if (!list) return;
    RE::BSAutoReadLock lock(list->rwLock);
    for (auto& item : list->data) {
        auto weapon = item.object ? item.object->As<RE::TESObjectWEAP>() : nullptr;
        if (!weapon) continue;
        for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get()) {
            if (!stack->IsEquipped()) continue;
            guard.remember(weapon->GetFormID(), !weapon->IsThrownWeapon() &&
                           !weapon->IsBoundWeapon() && !weapon->IsEmbeddedWeapon());
            break;
        }
    }
}
inline unsigned excludedDropLogs = 0;
inline std::optional<StackChoice> choose(RE::Actor& actor, const DeathGuard& guard) {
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
        std::uint32_t index = 0;
        for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get(), ++index) {
            if (!stack->GetCount() || !guard.allows(base->GetFormID(), stack->IsEquipped())) {
                continue;
            }
            // Quest protection is stack-specific. A separate ordinary copy of
            // the same base form should still be eligible for a normal drop.
            if (item.IsQuestObject(index)) {
                continue;
            }
            if (weaponfilter::eligible(*weapon, stack->extra.get(), true)) {
                // Keep only a genuine per-stack override. A null instance
                // pointer tells BGSObjectInstance to use the base form's data;
                // never wrap the weapon form's embedded default data as a
                // separately ref-counted instance.
                RE::TBO_InstanceData* instanceData = nullptr;
                if (auto extra = stack->extra.get()) {
                    if (auto instance = extra->GetByType<RE::ExtraInstanceData>();
                        instance && instance->base == weapon && instance->data) {
                        instanceData = instance->data.get();
                    }
                }
                return StackChoice{base, index, stack->GetCount(), attachments(stack->extra.get()),
                                   instanceData};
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
    if (!guard.identified) {
        REX::INFO("Death drop {:08X}: hand weapon unknown, leaving inventory intact", actor.GetFormID());
        return;
    }
    for (auto id : guard.reserved) {
        REX::INFO("Death drop {:08X}: reserved {:08X} for the game", actor.GetFormID(), id);
    }
    // Re-read stack indices after every operation; never hold the inventory
    // lock while calling the engine's actor-specific DropObject routine.
    constexpr unsigned cap = 32;
    unsigned dropped = 0;
    for (unsigned i = 0; i < cap; ++i) {
        if (!actor.IsDead(false) || !actor.inventoryList || actor.IsDeleted() || actor.IsDisabled()) {
            break;
        }
        auto c = choose(actor, guard);
        if (!c) {
            break;
        }
        if (c->count > static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max())) {
            break;
        }
        auto before = actor.GetInventoryObjectCount(c->base);
        if (before < c->count) {
            break;
        }
        RE::BGSObjectInstance instance(c->base, c->instanceData);
        RE::BSTSmallArray<std::uint32_t, 4> stackData;
        stackData.push_back(c->index);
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
        auto result = actor.DropObject(instance, &stackData, static_cast<std::int32_t>(c->count), &loc,
                                       &rotation);
        auto after = actor.GetInventoryObjectCount(c->base);
        if (!result || before < after || before - after != c->count) {
            REX::WARN("Death drop stopped: uncertain engine result for {:08X}, before {}, after {}",
                      c->base->GetFormID(), before, after);
            break; // never spawn a replacement or retry an uncertain result
        }
        auto world = result.get();
        if (!world || world->GetObjectReference() != c->base ||
            attachments(world->extraList.get()) != c->mods) {
            REX::WARN("Drop {:08X}: base or OMOD preservation unconfirmed, stopping without retry",
                      c->base->GetFormID());
            break;
        }
        REX::INFO("Drop {:08X}: base and {} active OMODs match inventory stack",
                  c->base->GetFormID(), c->mods.size());
        ++dropped;
        if (droppedHandles.size() < 128) {
            droppedHandles.push_back(result);
        }
        if (impulseStrength && launches.size() < 128) {
            auto now = Clock::now();
            launches.push_back({result, .24f * std::cos(a), .24f * std::sin(a), now + 50ms, now + 1500ms});
        }
        REX::INFO("Death drop {:08X}: Actor::DropObject spare stack {} x{}, new handle {:08X}",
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
        if (auto tasks = F4SE::GetTaskInterface()) {
            tasks->AddTask([h, dead, e]() mutable {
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
                    if (hostile && (dying.size() < 256 || dying.contains(id))) {
                        auto& state = dying[id];
                        if (state.expires < now) state.guard = {};
                        state.expires = now + 15s;
                        rememberEquipped(*actor, state.guard);
                    }
                    return;
                }
                DeathGuard guard;
                auto found = dying.find(id);
                if (found != dying.end()) {
                    if (found->second.expires >= now) {
                        hostile = true;
                        guard = std::move(found->second.guard);
                    }
                    dying.erase(found);
                }
                if (!hostile || processed.contains(id) || pending.contains(id) || pending.size() >= 128) {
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
inline bool registered = false;
inline void registerSink() {
    if (!registered) {
        if (auto source = RE::TESDeathEvent::GetEventSource()) {
            source->RegisterSink(&sink);
            registered = true;
        }
    }
}
} // namespace lootbeams::deathdrop
