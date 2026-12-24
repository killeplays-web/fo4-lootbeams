#pragma once
#include <RE/Fallout.h>
#include <RE/A/AIProcess.h>
#include <RE/H/HighProcessData.h>
#include <F4SE/F4SE.h>
#include "lootbeams/settings.hpp"
#include "lootbeams/loot_midget.hpp"
#include "weapon_filter.hpp"
#include "native_launch.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <limits>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace lootmidget {
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
inline constexpr std::string_view namePrefix = "Legendary Loot Midget";
inline std::atomic_bool session{false};
inline std::atomic_uint64_t epoch{0};
inline bool enabled = false;
inline unsigned spawnChance = 5;
inline std::mutex queueMutex;
inline std::vector<RE::TESFormID> loadedQueue;
struct Candidate {
    RE::ObjectRefHandle handle;
    std::string archetype;
    Clock::time_point due;
    Clock::time_point expires;
};
struct PendingDeath {
    RE::ObjectRefHandle handle;
    Clock::time_point due;
    Clock::time_point expires;
};
struct Launch {
    RE::ObjectRefHandle handle;
    float x = 0.f;
    float y = 0.f;
    Clock::time_point due;
    Clock::time_point expires;
};
inline std::unordered_map<RE::TESFormID, Candidate> candidates;
inline std::unordered_map<std::uint32_t, PendingDeath> pendingDeaths;
inline std::unordered_set<RE::TESFormID> attempted;
inline std::unordered_set<std::uint32_t> processedDeaths;
inline std::vector<Launch> launches;
inline std::unordered_map<RE::TESFormID, RE::ObjectRefHandle> midgetHandles;
inline std::unordered_map<RE::TESFormID, std::uint32_t> pitchedVoiceSoundIDs;
inline constexpr float voiceFrequencyRatio = 1.20f;
inline std::vector<RE::TESObjectWEAP*> rangedWeapons;
inline std::vector<RE::TESObjectWEAP*> epicWeapons;
inline std::vector<RE::TESObjectWEAP*> rareWeapons;
inline std::vector<RE::TESObjectWEAP*> meleeWeapons;
inline std::vector<RE::TESObjectARMO*> armorForms;
inline std::vector<RE::BGSMod::Attachment::Mod*> legendaryMods;
inline RE::BGSKeyword* legendaryAttachPoint = nullptr;
inline bool catalogReady = false;
inline std::mt19937 randomEngine{std::random_device{}()};

inline bool namedMidget(RE::Actor& actor) {
    const auto name = actor.GetDisplayFullName();
    return name && std::string_view(name).starts_with(namePrefix);
}
inline unsigned randomIndex(unsigned size) {
    return size ? std::uniform_int_distribution<unsigned>(0, size - 1)(randomEngine) : 0;
}
inline bool roll(unsigned chance) {
    return chance >= 100 || (chance && std::uniform_int_distribution<unsigned>(1, 100)(randomEngine) <= chance);
}
inline std::optional<std::string> archetype(RE::Actor& actor) {
    auto npc = actor.GetNPC();
    if (!npc || npc->IsUnique()) {
        return {};
    }
    for (const auto& entry : npc->factions) {
        if (!entry.faction || entry.rank < 0) {
            continue;
        }
        const char* raw = entry.faction->GetFormEditorID();
        if (!raw || !*raw) {
            continue;
        }
        std::string id(raw);
        std::transform(id.begin(), id.end(), id.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (id.find("raider") != std::string::npos) return "Raider";
        if (id.find("gunner") != std::string::npos) return "Gunner";
        if (id.find("brotherhood") != std::string::npos || id.find("bos") != std::string::npos) return "Brotherhood";
        if (id.find("synth") != std::string::npos) return "Synth";
        if (id.find("supermutant") != std::string::npos || id.find("super_mutant") != std::string::npos) return "Super Mutant";
        if (id.find("feralghoul") != std::string::npos || id.find("ghoul") != std::string::npos) return "Feral Ghoul";
        if (id.find("trapper") != std::string::npos) return "Trapper";
        if (id.find("childrenofatom") != std::string::npos || id.find("child_of_atom") != std::string::npos) return "Children of Atom";
        if (id.find("operator") != std::string::npos) return "Operator";
        if (id.find("disciple") != std::string::npos) return "Disciple";
        if (id.find("pack") != std::string::npos) return "Pack";
        if (id.find("forged") != std::string::npos) return "Forged";
        if (id.find("rustdevil") != std::string::npos) return "Rust Devil";
        if (id.find("nuka") != std::string::npos) return "Nuka-World";
    }
    return {};
}
inline bool sharesSpace(const RE::TESObjectREFR& a, const RE::TESObjectREFR& b) {
    auto ac = a.GetParentCell();
    auto bc = b.GetParentCell();
    if (!ac || !bc) return false;
    if (ac->IsInterior() || bc->IsInterior()) return ac == bc;
    return ac->worldSpace == bc->worldSpace;
}
inline bool hostileCandidate(RE::Actor& actor, RE::Actor* player, std::string* label = nullptr) {
    if (!player || &actor == player || actor.IsDead(false) || actor.IsDeleted() || actor.IsDisabled() ||
        !actor.GetParentCell() || !actor.GetHostileToActor(player)) {
        return false;
    }
    auto type = archetype(actor);
    if (!type) return false;
    if (label) *label = *type;
    return true;
}
inline void enforcePhysical(RE::Actor& actor) {
    actor.SetScale(0.20f);
    if (auto speed = RE::TESForm::GetFormByEditorID<RE::ActorValueInfo>(RE::BSFixedString("SpeedMult"))) {
        // Keep an existing saved midget at 2x without stacking another +100
        // temporary modifier whenever the actor is streamed back in.
        const float current = actor.GetModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, *speed);
        if (current < 100.f) {
            actor.ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, *speed, 100.f - current);
        }
    }
}
inline void apply(RE::Actor& actor, const std::string& label, RE::PlayerCharacter& player) {
    if (!actor.extraList) {
        actor.extraList.reset(new RE::ExtraDataList());
    }
    const auto display = std::string(namePrefix) + " - " + label;
    actor.extraList->SetOverrideName(display.c_str());
    midgetHandles.insert_or_assign(actor.GetFormID(), actor.GetHandle());
    pitchedVoiceSoundIDs.erase(actor.GetFormID());
    enforcePhysical(actor);

    const auto difficulty = static_cast<int>(player.GetDifficultyLevel());
    const auto multipliers = lootbeams::midget::difficultyMultipliers(difficulty);
    if (auto values = RE::ActorValue::GetSingleton()) {
        if (values->health) {
            const float baseHealth = std::max(1.f, actor.GetBaseActorValue(*values->health));
            const float targetHealth = std::max(1.f, baseHealth * multipliers.health);
            actor.SetBaseActorValue(*values->health, targetHealth);
            const float currentHealth = actor.GetActorValue(*values->health);
            if (std::isfinite(currentHealth)) {
                if (currentHealth < targetHealth) {
                    actor.RestoreActorValue(*values->health, targetHealth - currentHealth);
                } else if (currentHealth > targetHealth) {
                    actor.ModActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, *values->health,
                                        currentHealth - targetHealth);
                }
            }
        }
        if (values->attackDamageMult) {
            const float baseDamage = actor.GetBaseActorValue(*values->attackDamageMult);
            const float safeBaseDamage = std::isfinite(baseDamage) && baseDamage > 0.f ? baseDamage : 1.f;
            actor.SetBaseActorValue(*values->attackDamageMult, safeBaseDamage * multipliers.damage);
        }
    }
    REX::INFO("Loot Midget created: {:08X} ({}), difficulty {}, health x{:.2f}, damage x{:.2f}",
              actor.GetFormID(), label, difficulty, multipliers.health, multipliers.damage);
}
inline void buildCatalog() {
    if (catalogReady) return;
    auto data = RE::TESDataHandler::GetSingleton();
    if (!data) return;
    rangedWeapons.clear();
    epicWeapons.clear();
    rareWeapons.clear();
    meleeWeapons.clear();
    armorForms.clear();
    legendaryMods.clear();
    legendaryAttachPoint = RE::TESForm::GetFormByEditorID<RE::BGSKeyword>(RE::BSFixedString("ap_Legendary"));
    for (auto* weapon : data->GetFormArray<RE::TESObjectWEAP>()) {
        if (!weapon || weapon->IsBoundWeapon() || weapon->IsEmbeddedWeapon() ||
            !weaponfilter::eligible(*weapon, nullptr, true)) {
            continue;
        }
        if (weapon->IsMeleeWeapon()) {
            meleeWeapons.push_back(weapon);
        }
        if (weapon->IsRangedWeapon() && weapon->weaponData.ammo) {
            rangedWeapons.push_back(weapon);
            auto rating = ::classify(weapon, nullptr);
            if (rating && rating->tier == Tier::epic) epicWeapons.push_back(weapon);
            if (rating && rating->tier == Tier::rare) rareWeapons.push_back(weapon);
        }
    }
    for (auto* armor : data->GetFormArray<RE::TESObjectARMO>()) {
        if (armor) armorForms.push_back(armor);
    }
    if (legendaryAttachPoint) {
        for (auto* mod : data->GetFormArray<RE::BGSMod::Attachment::Mod>()) {
            if (!mod) continue;
            auto point = RE::BGSKeyword::GetTypedKeywordByIndex(RE::KeywordType::kAttachPoint,
                                                               mod->attachPoint.keywordIndex);
            if (point == legendaryAttachPoint) legendaryMods.push_back(mod);
        }
    }
    catalogReady = true;
    REX::INFO("Loot Midget catalog: {} ranged, {} epic, {} rare, {} melee, {} armor, {} legendary OMODs",
              rangedWeapons.size(), epicWeapons.size(), rareWeapons.size(), meleeWeapons.size(),
              armorForms.size(), legendaryMods.size());
}
inline std::optional<std::uint8_t> legendarySlot(RE::TESObjectWEAP& weapon) {
    if (!legendaryAttachPoint) return {};
    for (std::uint32_t i = 0; i < weapon.attachParents.size && i < 255; ++i) {
        auto point = RE::BGSKeyword::GetTypedKeywordByIndex(RE::KeywordType::kAttachPoint,
                                                            weapon.attachParents.array[i].keywordIndex);
        if (point == legendaryAttachPoint) return static_cast<std::uint8_t>(i);
    }
    return {};
}
struct GeneratedWeapon {
    RE::TESObjectWEAP* base = nullptr;
    RE::ExtraDataList* extra = nullptr;
};
inline std::optional<GeneratedWeapon> legendaryWeapon() {
    if (rangedWeapons.empty() || legendaryMods.empty()) return {};
    for (unsigned attempt = 0; attempt < 128; ++attempt) {
        auto weapon = rangedWeapons[randomIndex(static_cast<unsigned>(rangedWeapons.size()))];
        auto mod = legendaryMods[randomIndex(static_cast<unsigned>(legendaryMods.size()))];
        if (!weapon || !mod) continue;
        auto slot = legendarySlot(*weapon);
        if (!slot) continue;
        auto extra = new RE::ExtraDataList();
        extra->SetCount(1);
        auto instance = new RE::BGSObjectInstanceExtra();
        instance->AddMod(*mod, *slot, 0, true);
        bool found = false;
        for (const auto& entry : instance->GetIndexData()) {
            if (!entry.disabled && entry.objectID == mod->GetFormID()) {
                found = true;
                break;
            }
        }
        if (!found) {
            delete instance;
            delete extra;
            continue;
        }
        extra->AddExtra(instance);
        extra->CreateInstanceData(weapon, true);
        auto rating = ::classify(weapon, extra);
        if (rating && rating->tier == Tier::legendary) return GeneratedWeapon{weapon, extra};
        delete extra;
    }
    return {};
}
inline RE::TESObjectWEAP* tierWeapon(const std::vector<RE::TESObjectWEAP*>& pool,
                                      const std::unordered_set<RE::TESFormID>& used) {
    if (pool.empty()) return nullptr;
    for (unsigned attempt = 0; attempt < 64; ++attempt) {
        auto weapon = pool[randomIndex(static_cast<unsigned>(pool.size()))];
        if (weapon && !used.contains(weapon->GetFormID())) return weapon;
    }
    return nullptr;
}
inline bool dropStack(RE::Actor& actor, RE::TESBoundObject* base, std::uint32_t count,
                      RE::ExtraDataList* extra, unsigned ordinal) {
    if (!base || !actor.inventoryList || !count || count > 30000) return false;
    if (!extra) extra = new RE::ExtraDataList();
    extra->SetCount(static_cast<std::int16_t>(count));
    const auto expectedMods = deathdrop::attachments(extra);
    const auto beforeAdd = actor.GetInventoryObjectCount(base);
    actor.inventoryList->AddItem2(base, count, extra);
    const auto afterAdd = actor.GetInventoryObjectCount(base);
    if (afterAdd < beforeAdd || afterAdd - beforeAdd != count) {
        REX::WARN("Loot Midget item add uncertain for {:08X}; leaving inventory untouched", base->GetFormID());
        return false;
    }
    std::uint32_t stackIndex = std::numeric_limits<std::uint32_t>::max();
    RE::TBO_InstanceData* instanceData = nullptr;
    {
        auto list = actor.inventoryList;
        RE::BSAutoReadLock lock(list->rwLock);
        for (auto& item : list->data) {
            if (item.object != base) continue;
            std::uint32_t index = 0;
            for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get(), ++index) {
                if (stack->extra.get() == extra && stack->GetCount() >= count) {
                    stackIndex = index;
                    instanceData = item.GetInstanceData(index);
                    break;
                }
            }
            if (stackIndex != std::numeric_limits<std::uint32_t>::max()) break;
        }
    }
    if (stackIndex == std::numeric_limits<std::uint32_t>::max()) {
        REX::WARN("Loot Midget cannot identify newly added stack {:08X}; leaving it on the corpse", base->GetFormID());
        return false;
    }
    RE::BGSObjectInstance instance(base, instanceData);
    RE::BSTSmallArray<std::uint32_t, 4> stackData;
    stackData.push_back(stackIndex);
    auto location = actor.GetPosition();
    const float angle = static_cast<float>(ordinal) * 2.39996323f;
    const float radius = 18.f + 13.f * static_cast<float>(ordinal % 4);
    location.x += radius * std::cos(angle);
    location.y += radius * std::sin(angle);
    location.z += 48.f + 7.f * static_cast<float>(ordinal % 3);
    RE::NiPoint3 rotation{};
    auto result = actor.DropObject(instance, &stackData, static_cast<std::int32_t>(count), &location, &rotation);
    const auto afterDrop = actor.GetInventoryObjectCount(base);
    if (!result || beforeAdd + count < afterDrop || beforeAdd + count - afterDrop != count) {
        REX::WARN("Loot Midget Actor::DropObject uncertain for {:08X}; no replacement will be spawned",
                  base->GetFormID());
        return false;
    }
    auto world = result.get();
    if (!world || world->GetObjectReference() != base) {
        REX::WARN("Loot Midget dropped reference check failed for {:08X}", base->GetFormID());
        return false;
    }
    if (deathdrop::attachments(world->extraList.get()) != expectedMods) {
        REX::WARN("Loot Midget OMOD preservation unconfirmed for {:08X}; refusing to mark it verified",
                  base->GetFormID());
        return false;
    }
    if (launches.size() < 64) {
        const auto now = Clock::now();
        launches.push_back({result, .34f * std::cos(angle), .34f * std::sin(angle), now + 60ms, now + 1800ms});
    }
    return true;
}
inline bool dropWeapon(RE::Actor& actor, RE::TESObjectWEAP* weapon, RE::ExtraDataList* extra, unsigned ordinal) {
    if (!weapon) return false;
    return dropStack(actor, weapon, 1, extra, ordinal);
}
inline bool dropMidgetPack(RE::Actor& actor) {
    buildCatalog();
    if (epicWeapons.empty() || rareWeapons.empty() || rangedWeapons.empty() || legendaryMods.empty()) {
        REX::WARN("Loot Midget {:08X}: required tier catalog is incomplete; no partial weapon pack generated",
                  actor.GetFormID());
        return false;
    }
    unsigned ordinal = 0;
    std::unordered_set<RE::TESFormID> used;
    std::vector<RE::TESObjectWEAP*> rolledWeapons;
    for (unsigned i = 0; i < lootbeams::midget::weaponCounts[0]; ++i) {
        auto generated = legendaryWeapon();
        if (!generated || !generated->base || used.contains(generated->base->GetFormID())) {
            REX::WARN("Loot Midget {:08X}: couldn't generate a distinct legendary weapon", actor.GetFormID());
            continue;
        }
        used.insert(generated->base->GetFormID());
        rolledWeapons.push_back(generated->base);
        dropWeapon(actor, generated->base, generated->extra, ordinal++);
    }
    for (unsigned i = 0; i < lootbeams::midget::weaponCounts[1]; ++i) {
        auto weapon = tierWeapon(epicWeapons, used);
        if (!weapon) {
            REX::WARN("Loot Midget {:08X}: epic weapon pool exhausted", actor.GetFormID());
            continue;
        }
        used.insert(weapon->GetFormID());
        rolledWeapons.push_back(weapon);
        dropWeapon(actor, weapon, nullptr, ordinal++);
    }
    for (unsigned i = 0; i < lootbeams::midget::weaponCounts[2]; ++i) {
        auto weapon = tierWeapon(rareWeapons, used);
        if (!weapon) {
            REX::WARN("Loot Midget {:08X}: rare weapon pool exhausted", actor.GetFormID());
            continue;
        }
        used.insert(weapon->GetFormID());
        rolledWeapons.push_back(weapon);
        dropWeapon(actor, weapon, nullptr, ordinal++);
    }
    const bool bonusArmor = roll(30) && !armorForms.empty();
    const bool bonusMelee = roll(30) && !meleeWeapons.empty();
    if (bonusArmor) {
        auto armor = armorForms[randomIndex(static_cast<unsigned>(armorForms.size()))];
        dropStack(actor, armor, 1, nullptr, ordinal++);
    }
    if (bonusMelee) {
        auto melee = meleeWeapons[randomIndex(static_cast<unsigned>(meleeWeapons.size()))];
        dropWeapon(actor, melee, nullptr, ordinal++);
    }
    const unsigned ammoCount = lootbeams::midget::ammoStacks({bonusArmor, bonusMelee});
    for (unsigned i = 0; i < ammoCount && !rolledWeapons.empty(); ++i) {
        auto weapon = rolledWeapons[randomIndex(static_cast<unsigned>(rolledWeapons.size()))];
        if (!weapon || !weapon->weaponData.ammo) continue;
        const auto quantity = std::uniform_int_distribution<unsigned>(20, 45)(randomEngine);
        dropStack(actor, weapon->weaponData.ammo, quantity, nullptr, ordinal++);
    }
    REX::INFO("Loot Midget {:08X}: attempted 8 weapon tiers, bonus armor {}, bonus melee {}, ammo stacks {}",
              actor.GetFormID(), bonusArmor, bonusMelee, ammoCount);
    return true;
}
inline void queueDeath(RE::ObjectRefHandle handle) {
    const auto key = handle.get_handle();
    if (!key || processedDeaths.contains(key) || pendingDeaths.contains(key) || pendingDeaths.size() >= 128) {
        return;
    }
    auto now = Clock::now();
    pendingDeaths.emplace(key, PendingDeath{handle, now + 750ms, now + 10s});
}
inline void onLoaded(RE::TESFormID id, bool loaded) {
    if (!loaded || !id || !session.load()) return;
    std::lock_guard lock(queueMutex);
    if (loadedQueue.size() < 2048) loadedQueue.push_back(id);
}
inline void seedLoadedActors() {
    if (auto tes = RE::TES::GetSingleton()) {
        tes->ForEachReference([](RE::TESObjectREFR* ref) {
            if (ref && ref->As<RE::Actor>()) onLoaded(ref->GetFormID(), true);
            return RE::BSContainer::ForEachResult::kContinue;
        });
    }
}
inline void loadConfig(const settings::Values& values) {
    enabled = settings::number(values, "lootmidget:bLootMidgets", 0, 0, 1) != 0;
    spawnChance = static_cast<unsigned>(settings::number(values, "lootmidget:iLootMidgetChance", 5, 0, 100));
    REX::INFO("Loot Midgets: {}, spawn chance {}%", enabled ? "enabled" : "disabled", spawnChance);
}
inline void clear() {
    session = false;
    ++epoch;
    {
        std::lock_guard lock(queueMutex);
        loadedQueue.clear();
    }
    candidates.clear();
    pendingDeaths.clear();
    attempted.clear();
    processedDeaths.clear();
    launches.clear();
    midgetHandles.clear();
    pitchedVoiceSoundIDs.clear();
}
inline void begin(const settings::Values& values) {
    clear();
    loadConfig(values);
    buildCatalog();
    session = true;
    seedLoadedActors();
}
inline void tick() {
    if (!session) return;
    auto now = Clock::now();
    auto player = RE::PlayerCharacter::GetSingleton();
    std::vector<RE::TESFormID> batch;
    {
        std::lock_guard lock(queueMutex);
        batch.swap(loadedQueue);
    }
    if (enabled && player) {
        unsigned budget = 96;
        for (auto id : batch) {
            if (!budget--) break;
            auto ref = RE::TESForm::GetFormByID<RE::TESObjectREFR>(id);
            auto actor = ref ? ref->As<RE::Actor>() : nullptr;
            if (!actor) continue;
            if (namedMidget(*actor)) {
                midgetHandles.insert_or_assign(id, actor->GetHandle());
                pitchedVoiceSoundIDs.erase(id);
                enforcePhysical(*actor);
                continue;
            }
            if (attempted.contains(id) || candidates.contains(id)) continue;
            std::string label;
            if (!hostileCandidate(*actor, player, &label)) continue;
            if (candidates.size() < 512) {
                candidates.emplace(id, Candidate{actor->GetHandle(), std::move(label), now + 1500ms, now + 9s});
            }
        }
        for (auto it = candidates.begin(); it != candidates.end();) {
            auto ref = it->second.handle.get();
            auto actor = ref ? ref->As<RE::Actor>() : nullptr;
            if (!actor || actor->IsDeleted() || actor->IsDisabled() || actor->IsDead(false) ||
                !actor->GetParentCell() || !player->GetParentCell() ||
                !sharesSpace(*actor, *player) ||
                std::hypot(actor->GetPosition().x - player->GetPosition().x,
                           actor->GetPosition().y - player->GetPosition().y,
                           actor->GetPosition().z - player->GetPosition().z) > 2400.f) {
                it = candidates.erase(it);
                continue;
            }
            if (now < it->second.due) {
                ++it;
                continue;
            }
            unsigned nearby = 0;
            for (const auto& [otherID, otherCandidate] : candidates) {
                auto otherRef = otherCandidate.handle.get();
                auto other = otherRef ? otherRef->As<RE::Actor>() : nullptr;
                if (!other || !sharesSpace(*actor, *other) || other->IsDead(false) ||
                    !other->GetHostileToActor(player)) {
                    continue;
                }
                if (std::hypot(actor->GetPosition().x - other->GetPosition().x,
                               actor->GetPosition().y - other->GetPosition().y,
                               actor->GetPosition().z - other->GetPosition().z) <= 1400.f) {
                    ++nearby;
                }
            }
            const auto id = it->first;
            if (nearby < 2 && now < it->second.expires) {
                it->second.due = now + 500ms;
                ++it;
                continue;
            }
            const auto label = it->second.archetype;
            attempted.insert(id);
            it = candidates.erase(it);
            if (nearby >= 2 && roll(spawnChance)) {
                apply(*actor, label, *player);
            }
        }
    }
    for (auto it = pendingDeaths.begin(); it != pendingDeaths.end();) {
        if (now >= it->second.expires) {
            it = pendingDeaths.erase(it);
            continue;
        }
        if (now < it->second.due) {
            ++it;
            continue;
        }
        auto ref = it->second.handle.get();
        auto actor = ref ? ref->As<RE::Actor>() : nullptr;
        if (!actor || !actor->IsDead(false) || actor->IsDeleted() || actor->IsDisabled() ||
            !actor->GetParentCell() || !actor->inventoryList) {
            ++it;
            continue;
        }
        const auto key = it->first;
        it = pendingDeaths.erase(it);
        if (!processedDeaths.insert(key).second) continue;
        dropMidgetPack(*actor);
    }
}
inline void tickVoicePitch() {
    if (!session || !enabled || midgetHandles.empty()) return;

    for (auto it = midgetHandles.begin(); it != midgetHandles.end();) {
        const auto formID = it->first;
        auto ref = it->second.get();
        auto actor = ref ? ref->As<RE::Actor>() : nullptr;
        if (!actor || actor->IsDeleted() || actor->IsDisabled() || !namedMidget(*actor)) {
            pitchedVoiceSoundIDs.erase(formID);
            it = midgetHandles.erase(it);
            continue;
        }

        auto process = actor->currentProcess;
        auto high = process ? process->high : nullptr;
        if (!high) {
            pitchedVoiceSoundIDs.erase(formID);
            ++it;
            continue;
        }

        // Fallout 4's ACTOR_SOUND_HANDLE_VOICE enum value is 0.
        // HighProcessData::soundHandle[0] is this actor's own voice handle;
        // do not touch the shared AudioCategoryVOCPlayer category.
        auto& voice = high->soundHandle[0];
        if (!voice.IsValid() || !voice.IsPlaying()) {
            pitchedVoiceSoundIDs.erase(formID);
            ++it;
            continue;
        }

        const auto soundID = voice.soundID;
        const auto previous = pitchedVoiceSoundIDs.find(formID);
        if (previous == pitchedVoiceSoundIDs.end() || previous->second != soundID) {
            if (voice.SetFrequency(voiceFrequencyRatio)) {
                pitchedVoiceSoundIDs.insert_or_assign(formID, soundID);
                REX::INFO("Loot Midget voice pitch applied: actor {:08X}, sound {:08X}, ratio {:.2f}",
                          formID, soundID, voiceFrequencyRatio);
            }
        }
        ++it;
    }
}
inline void tickLaunches() {
    if (!session || launches.empty()) return;
    const auto now = Clock::now();
    unsigned budget = 8;
    for (auto it = launches.begin(); it != launches.end();) {
        if (now >= it->expires) {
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
        auto result = deathdrop::nativeLaunch(*ref, it->x, it->y, 8);
        if (result == deathdrop::LaunchResult::retry) {
            it->due = now + 50ms;
            ++it;
            continue;
        }
        REX::INFO("Loot Midget launch {:08X}: {} ({})", it->handle.get_handle(),
                  result == deathdrop::LaunchResult::applied       ? "applied"
                  : result == deathdrop::LaunchResult::unconfirmed ? "unconfirmed"
                  : result == deathdrop::LaunchResult::skip        ? "skipped"
                                                                    : "retry",
                  deathdrop::launchReason);
        it = launches.erase(it);
    }
}
class DeathSink final : public RE::BSTEventSink<RE::TESDeathEvent> {
  public:
    RE::BSEventNotifyControl ProcessEvent(const RE::TESDeathEvent& event,
                                          RE::BSTEventSource<RE::TESDeathEvent>*) override {
        if (!session || !event.dead || !event.actorDying) return RE::BSEventNotifyControl::kContinue;
        auto handle = event.actorDying->GetHandle();
        if (!handle) return RE::BSEventNotifyControl::kContinue;
        const auto e = epoch.load();
        if (auto tasks = F4SE::GetTaskInterface()) {
            tasks->AddTask([handle, e]() mutable {
                if (!session || epoch.load() != e) return;
                auto ref = handle.get();
                auto actor = ref ? ref->As<RE::Actor>() : nullptr;
                if (actor && namedMidget(*actor)) queueDeath(handle);
            });
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};
inline DeathSink deathSink;
inline bool registered = false;
inline void registerSink() {
    if (registered) return;
    if (auto source = RE::TESDeathEvent::GetEventSource()) {
        source->RegisterSink(&deathSink);
        registered = true;
    }
}
}  // namespace lootmidget
