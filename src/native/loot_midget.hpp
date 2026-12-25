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
// Every eligible hostile seen, rolled or not, so group size does not shrink after a roll.
inline std::unordered_map<RE::TESFormID, RE::ObjectRefHandle> hostiles;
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
inline std::vector<RE::TESObjectWEAP*> epicMelee;
inline std::vector<RE::TESObjectWEAP*> rareMelee;
inline std::vector<RE::TESObjectARMO*> epicArmor;
inline std::vector<RE::TESObjectARMO*> rareArmor;
inline std::vector<RE::BGSMod::Attachment::Mod*> legendaryMods;
inline std::vector<RE::BGSMod::Attachment::Mod*> legendaryArmorMods;
struct Blessing {
    RE::ObjectRefHandle handle;
    Clock::time_point due;
    unsigned calls = 0;
};
inline std::vector<Blessing> blessings;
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
struct KnownFaction {
    RE::TESFormID id;
    const char* plugin;
    const char* label;
};
// Fallout 4 discards faction editor IDs at runtime, so match factions by FormID.
inline constexpr std::array<KnownFaction, 10> knownFactions{{
    {0x01CBED, "Fallout4.esm", "Raider"},
    {0x058303, "Fallout4.esm", "Gunner"},
    {0x05DE41, "Fallout4.esm", "Brotherhood"},
    {0x077C6C, "Fallout4.esm", "Feral Ghoul"},
    {0x13101D, "Fallout4.esm", "Forged"},
    {0x00F438, "DLCNukaWorld.esm", "Disciple"},
    {0x00F439, "DLCNukaWorld.esm", "Operator"},
    {0x00F43A, "DLCNukaWorld.esm", "Pack"},
    {0x004385, "DLCRobot.esm", "Rust Devil"},
    {0x02FB84, "DLCCoast.esm", "Children of Atom"},
}};
inline std::optional<std::string> archetype(RE::Actor& actor) {
    auto npc = actor.GetNPC();
    auto data = RE::TESDataHandler::GetSingleton();
    if (!npc || !data || npc->IsUnique()) {
        return {};
    }
    for (const auto& known : knownFactions) {
        auto faction = data->LookupForm<RE::TESFaction>(known.id, known.plugin);
        if (!faction) continue;
        for (const auto& entry : npc->factions) {
            if (entry.faction == faction && entry.rank >= 0) return known.label;
        }
    }
    // Races keep their editor IDs, which also covers modded NPCs using them.
    if (auto race = actor.race) {
        std::string id(race->formEditorID.c_str());
        std::transform(id.begin(), id.end(), id.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (id.find("behemoth") != std::string::npos) return {};
        if (id.find("supermutant") != std::string::npos) return "Super Mutant";
        if (id.find("feralghoul") != std::string::npos) return "Feral Ghoul";
        if (id.find("synthgen") != std::string::npos) return "Synth";
    }
    return {};
}
// Skips creature skins and other non-playable or nameless utility armor.
inline bool droppableArmor(RE::TESObjectARMO& armor) {
    const auto name = armor.GetFullName();
    return armor.GetPlayable(nullptr) && name && *name && armor.armorData.value > 0 && !armor.modelArray.empty();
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
    epicMelee.clear();
    rareMelee.clear();
    epicArmor.clear();
    rareArmor.clear();
    for (auto* weapon : data->GetFormArray<RE::TESObjectWEAP>()) {
        if (!weapon || weapon->IsBoundWeapon() || weapon->IsEmbeddedWeapon() ||
            !weaponfilter::eligible(*weapon, nullptr, true)) {
            continue;
        }
        if (weapon->IsMeleeWeapon()) {
            meleeWeapons.push_back(weapon);
            auto rating = ::classify(weapon, nullptr);
            if (rating && rating->tier == Tier::epic) epicMelee.push_back(weapon);
            if (rating && rating->tier == Tier::rare) rareMelee.push_back(weapon);
        }
        if (weapon->IsRangedWeapon() && weapon->weaponData.ammo) {
            rangedWeapons.push_back(weapon);
            auto rating = ::classify(weapon, nullptr);
            if (rating && rating->tier == Tier::epic) epicWeapons.push_back(weapon);
            if (rating && rating->tier == Tier::rare) rareWeapons.push_back(weapon);
        }
    }
    for (auto* armor : data->GetFormArray<RE::TESObjectARMO>()) {
        if (!armor || !droppableArmor(*armor)) continue;
        armorForms.push_back(armor);
        // Same value bands the loot beams use for armor.
        const auto tier = lootbeams::loot::byValue(armor->armorData.value, false).tier;
        if (tier == Tier::epic) epicArmor.push_back(armor);
        if (tier == Tier::rare) rareArmor.push_back(armor);
    }
    catalogReady = true;
    REX::INFO("Loot Midget catalog: {} ranged, {} epic, {} rare, {} melee, {} armor",
              rangedWeapons.size(), epicWeapons.size(), rareWeapons.size(), meleeWeapons.size(),
              armorForms.size());
}
// Give a weapon its default object-template parts (receiver, barrel, ...), as
// modded weapons often define those, and their attach points, only there.
inline RE::ExtraDataList* defaultExtra(RE::TESBoundObject& item) {
    auto extra = new RE::ExtraDataList();
    extra->SetCount(1);
    RE::BGSMod::Template::Items::CreateInstanceDataForObjectAndExtra(item, *extra, nullptr, true);
    return extra;
}
// Mods the item's own templates use, so they are made for it. Mod collections
// (which vanilla and modded templates rely on) are expanded to their members.
inline void collectMods(RE::BGSMod::Attachment::Mod* mod, unsigned depth,
                        std::unordered_set<RE::BGSMod::Attachment::Mod*>& out) {
    if (!mod || depth > 6) return;
    RE::BGSMod::Attachment::Mod::Data data{};
    mod->GetData(data);
    if (data.attachments && data.attachmentCount) {
        for (std::uint32_t i = 0; i < data.attachmentCount; ++i) {
            collectMods(data.attachments[i].mod, depth + 1, out);
        }
    } else if (!ruleLegendaryMods.contains(mod->GetFormID())) {
        out.insert(mod);
    }
}
inline std::int32_t modValue(RE::BGSMod::Attachment::Mod& mod) {
    auto loose = mod.GetLooseMod();
    return loose ? loose->GetFormValue() : 0;
}
inline void randomizeMods(RE::TESBoundObject& item, RE::BGSObjectInstanceExtra& instance,
                          lootbeams::midget::ModOdds odds) {
    std::unordered_set<RE::BGSMod::Attachment::Mod*> pool;
    for (auto* combination : item.objectTemplate.items) {
        if (!combination) continue;
        RE::BGSMod::Container::Data data{};
        combination->GetData(&data);
        if (!data.attachments) continue;
        for (std::uint32_t i = 0; i < data.attachmentCount; ++i) {
            collectMods(data.attachments[i].mod, 0, pool);
        }
    }
    std::unordered_map<std::uint16_t, std::vector<RE::BGSMod::Attachment::Mod*>> slots;
    for (auto* mod : pool) slots[mod->attachPoint.keywordIndex].push_back(mod);
    for (auto& [slot, mods] : slots) {
        if (mods.size() < 2 || !roll(odds.chance)) continue;
        RE::BGSMod::Attachment::Mod* best = nullptr;
        for (unsigned i = 0; i < odds.picks; ++i) {
            auto mod = mods[randomIndex(static_cast<unsigned>(mods.size()))];
            if (!best || modValue(*mod) > modValue(*best)) best = mod;
        }
        instance.AddMod(*best, 0, 0, true);
    }
}
// Default parts plus random upgrades; tier 0 legendary, 1 epic, 2 rare.
inline RE::ExtraDataList* rolledExtra(RE::TESBoundObject& item, unsigned tier) {
    auto extra = defaultExtra(item);
    if (auto instance = extra->GetByType<RE::BGSObjectInstanceExtra>()) {
        randomizeMods(item, *instance, lootbeams::midget::modOdds[tier]);
        extra->CreateInstanceData(&item, true);
    }
    return extra;
}
inline constexpr const char* legendaryScript = "LegendaryItemQuestScript";
inline std::optional<std::size_t> legendaryQuestHandle(RE::BSScript::IVirtualMachine& vm) {
    auto data = RE::TESDataHandler::GetSingleton();
    auto quest = data ? data->LookupForm<RE::TESQuest>(0x1CCDA5, "Fallout4.esm") : nullptr;
    if (!quest) return {};
    auto& policy = vm.GetObjectHandlePolicy();
    const auto handle = policy.GetHandleForObject(RE::BSScript::GetVMTypeID<RE::TESQuest>(), quest);
    if (handle == policy.EmptyHandle()) return {};
    return handle;
}
// Reads the weapon and armor effects the game itself can roll, including ones that mods
// added to LegendaryModRules, whatever attach point they use.
inline void refreshLegendaryMods() {
    legendaryMods.clear();
    legendaryArmorMods.clear();
    auto game = RE::GameVM::GetSingleton();
    auto vm = game ? game->GetVM() : nullptr;
    if (!vm) return;
    auto handle = legendaryQuestHandle(*vm);
    RE::BSTSmartPointer<RE::BSScript::Object> script;
    if (!handle || !vm->FindBoundObject(*handle, legendaryScript, false, script, false) || !script) return;
    auto property = script->GetProperty("LegendaryModRules");
    if (!property || !property->is<RE::BSScript::Array>()) return;
    auto rules = RE::BSScript::get<RE::BSScript::Array>(*property);
    if (!rules) return;
    std::unordered_set<RE::TESFormID> seen;
    for (std::uint32_t i = 0; i < rules->size(); ++i) {
        auto& element = (*rules)[i];
        if (!element.is<RE::BSScript::Struct>()) continue;
        auto rule = RE::BSScript::get<RE::BSScript::Struct>(element);
        if (!rule || !rule->type) continue;
        auto member = rule->type->varNameIndexMap.find("LegendaryObjectMod");
        if (member == rule->type->varNameIndexMap.end()) continue;
        auto& value = rule->variables[member->second];
        if (!value.is<RE::BSScript::Object>()) continue;
        auto mod = RE::BSScript::UnpackVariable<RE::BGSMod::Attachment::Mod>(value);
        if (!mod) continue;
        const auto target = mod->targetFormType.get();
        if (target != RE::ENUM_FORM_ID::kWEAP && target != RE::ENUM_FORM_ID::kARMO) continue;
        if (seen.insert(mod->GetFormID()).second) {
            (target == RE::ENUM_FORM_ID::kWEAP ? legendaryMods : legendaryArmorMods).push_back(mod);
            ruleLegendaryMods.insert(mod->GetFormID());
        }
    }
}
// True when the assembled weapon has a slot that some rule effect fits.
inline bool hasLegendarySlot(RE::TESBoundObject& item,
                             const std::vector<RE::BGSMod::Attachment::Mod*>& mods) {
    auto extra = defaultExtra(item);
    auto instance = extra->GetByType<RE::BGSObjectInstanceExtra>();
    if (!instance) {
        instance = new RE::BGSObjectInstanceExtra();
        extra->AddExtra(instance);
    }
    std::unordered_set<std::uint16_t> tried;
    bool fits = false;
    for (auto* mod : mods) {
        // One probe per distinct attach point is enough.
        if (!tried.insert(mod->attachPoint.keywordIndex).second) continue;
        instance->AddMod(*mod, 0, 0, true);
        for (const auto& entry : instance->GetIndexData()) {
            fits = fits || (!entry.disabled && entry.objectID == mod->GetFormID());
        }
        if (fits) break;
    }
    delete extra;
    return fits;
}
// Let the game's script pick and attach the effect, so every allowed and
// disallowed keyword rule (vanilla or modded) applies.
inline bool requestLegendary(RE::TESObjectREFR& item) {
    auto game = RE::GameVM::GetSingleton();
    auto vm = game ? game->GetVM() : nullptr;
    if (!vm) return false;
    auto handle = legendaryQuestHandle(*vm);
    if (!handle) return false;
    RE::TESObjectREFR* target = &item;
    RE::BGSListForm* none = nullptr;
    return vm->DispatchMethodCall(*handle, legendaryScript, "AddLegendaryMod",
                                  RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor>{}, target, none, none);
}
inline void tickBlessings() {
    const auto now = Clock::now();
    for (auto it = blessings.begin(); it != blessings.end();) {
        if (now < it->due) {
            ++it;
            continue;
        }
        auto ref = it->handle.get();
        if (!ref || ref->IsDeleted()) {
            it = blessings.erase(it);
            continue;
        }
        if (::legendary(ref->extraList.get())) {
            REX::INFO("Loot Midget legendary effect confirmed on {:08X}", it->handle.get_handle());
            it = blessings.erase(it);
        } else if (it->calls < 2 && requestLegendary(*ref)) {
            ++it->calls;
            it->due = now + 3s;
            ++it;
        } else {
            REX::WARN("Loot Midget: no legendary effect attached to {:08X}; check the legendary rules",
                      it->handle.get_handle());
            it = blessings.erase(it);
        }
    }
}
template <class T>
RE::TESBoundObject* pickFrom(const std::vector<T*>& pool, const std::unordered_set<RE::TESFormID>& used,
                             const std::vector<RE::BGSMod::Attachment::Mod*>* legendarySlotFor) {
    for (unsigned attempt = 0; !pool.empty() && attempt < 128; ++attempt) {
        auto item = pool[randomIndex(static_cast<unsigned>(pool.size()))];
        if (!item || used.contains(item->GetFormID())) continue;
        if (legendarySlotFor && !hasLegendarySlot(*item, *legendarySlotFor)) continue;
        return item;
    }
    return nullptr;
}
// Guns, melee and armor share every slot equally; an empty category is skipped.
inline RE::TESBoundObject* pickDrop(unsigned tier, const std::unordered_set<RE::TESFormID>& used) {
    std::array<unsigned, 3> order{0, 1, 2};
    std::shuffle(order.begin(), order.end(), randomEngine);
    for (auto category : order) {
        RE::TESBoundObject* item = nullptr;
        if (category == 0) {
            item = pickFrom(tier == 0 ? rangedWeapons : tier == 1 ? epicWeapons : rareWeapons, used,
                            tier == 0 ? &legendaryMods : nullptr);
        } else if (category == 1) {
            item = pickFrom(tier == 0 ? meleeWeapons : tier == 1 ? epicMelee : rareMelee, used,
                            tier == 0 ? &legendaryMods : nullptr);
        } else {
            item = pickFrom(tier == 0 ? armorForms : tier == 1 ? epicArmor : rareArmor, used,
                            tier == 0 ? &legendaryArmorMods : nullptr);
        }
        if (item) return item;
    }
    return nullptr;
}
inline bool dropStack(RE::Actor& actor, RE::TESBoundObject* base, std::uint32_t count,
                      RE::ExtraDataList* extra, unsigned ordinal,
                     RE::ObjectRefHandle* dropped = nullptr) {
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
    if (dropped) *dropped = result;
    if (launches.size() < 64) {
        const auto now = Clock::now();
        launches.push_back({result, .34f * std::cos(angle), .34f * std::sin(angle), now + 60ms, now + 1800ms});
    }
    return true;
}
inline bool dropMidgetPack(RE::Actor& actor) {
    buildCatalog();
    refreshLegendaryMods();
    if (rangedWeapons.empty()) {
        REX::WARN("Loot Midget {:08X}: weapon catalog is empty; nothing generated", actor.GetFormID());
        return false;
    }
    unsigned ordinal = 0;
    std::unordered_set<RE::TESFormID> used;
    std::vector<RE::TESAmmo*> gunAmmo;
    for (unsigned tier = 0; tier < lootbeams::midget::dropCounts.size(); ++tier) {
        for (unsigned i = 0; i < lootbeams::midget::dropCounts[tier]; ++i) {
            auto item = pickDrop(tier, used);
            if (!item) {
                REX::WARN("Loot Midget {:08X}: no item left for tier {}", actor.GetFormID(), tier);
                continue;
            }
            used.insert(item->GetFormID());
            auto extra = rolledExtra(*item, tier);
            // Read the ammo from the modded instance: a receiver can change it.
            RE::TESAmmo* ammo = nullptr;
            if (auto weapon = item->As<RE::TESObjectWEAP>(); weapon && weapon->IsRangedWeapon()) {
                ammo = weaponfilter::instance(*weapon, extra).ammo;
            }
            RE::ObjectRefHandle world;
            if (!dropStack(actor, item, 1, extra, ordinal++, &world)) continue;
            if (ammo && std::find(gunAmmo.begin(), gunAmmo.end(), ammo) == gunAmmo.end()) {
                gunAmmo.push_back(ammo);
            }
            // Attach the legendary effect after the toss has finished.
            if (tier == 0) blessings.push_back({world, Clock::now() + 2s});
        }
    }
    // Two ammo stacks, for two of the dropped guns where possible.
    std::shuffle(gunAmmo.begin(), gunAmmo.end(), randomEngine);
    if (gunAmmo.empty()) {
        auto weapon = rangedWeapons[randomIndex(static_cast<unsigned>(rangedWeapons.size()))];
        if (weapon && weapon->weaponData.ammo) gunAmmo.push_back(weapon->weaponData.ammo);
    }
    for (unsigned i = 0; i < lootbeams::midget::ammoStackCount && !gunAmmo.empty(); ++i) {
        auto ammo = gunAmmo[i % gunAmmo.size()];
        const auto range = lootbeams::midget::ammoRange(ammo->value);
        const auto quantity = std::uniform_int_distribution<unsigned>(range.low, range.high)(randomEngine);
        dropStack(actor, ammo, quantity, nullptr, ordinal++);
    }
    REX::INFO("Loot Midget {:08X}: {} tiered items and ammo dropped or attempted", actor.GetFormID(), used.size());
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
    if (loadedQueue.size() < 16384) loadedQueue.push_back(id);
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
    hostiles.clear();
    processedDeaths.clear();
    launches.clear();
    blessings.clear();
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
        for (std::size_t index = 0; index < batch.size(); ++index) {
            const auto id = batch[index];
            auto ref = RE::TESForm::GetFormByID<RE::TESObjectREFR>(id);
            auto actor = ref ? ref->As<RE::Actor>() : nullptr;
            if (!actor) continue;
            if (!budget) {
                std::lock_guard lock(queueMutex);
                loadedQueue.insert(loadedQueue.begin(), batch.begin() + index, batch.end());
                break;
            }
            --budget;
            if (namedMidget(*actor)) {
                midgetHandles.insert_or_assign(id, actor->GetHandle());
                pitchedVoiceSoundIDs.erase(id);
                enforcePhysical(*actor);
                hostiles.insert_or_assign(id, actor->GetHandle());
                continue;
            }
            std::string label;
            if (!hostileCandidate(*actor, player, &label)) continue;
            hostiles.insert_or_assign(id, actor->GetHandle());
            if (attempted.contains(id) || candidates.contains(id)) continue;
            if (candidates.size() < 512) {
                candidates.emplace(id, Candidate{actor->GetHandle(), std::move(label), now + 1500ms, now + 9s});
            }
        }
        for (auto it = candidates.begin(); it != candidates.end();) {
            auto ref = it->second.handle.get();
            auto actor = ref ? ref->As<RE::Actor>() : nullptr;
            if (!actor || actor->IsDeleted() || actor->IsDisabled() || actor->IsDead(false) ||
                !actor->GetParentCell()) {
                it = candidates.erase(it);
                continue;
            }
            if (!sharesSpace(*actor, *player) ||
                std::hypot(actor->GetPosition().x - player->GetPosition().x,
                           actor->GetPosition().y - player->GetPosition().y,
                           actor->GetPosition().z - player->GetPosition().z) > 2400.f) {
                // Not in range yet: check again later, with a fresh group-wait window.
                it->second.due = now + 500ms;
                it->second.expires = now + 9s;
                ++it;
                continue;
            }
            if (now < it->second.due) {
                ++it;
                continue;
            }
            unsigned nearby = 0;
            for (const auto& [otherID, otherHandle] : hostiles) {
                auto otherRef = otherHandle.get();
                auto other = otherRef ? otherRef->As<RE::Actor>() : nullptr;
                if (!other || !sharesSpace(*actor, *other) || other->IsDead(false) ||
                    other->IsDeleted() || other->IsDisabled() ||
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
            // A fixed roll per actor: reloading a save cannot reroll it.
            const bool chosen = lootbeams::midget::spawnRoll(id, spawnChance);
            attempted.insert(id);
            it = candidates.erase(it);
            if (nearby >= 2 && chosen) {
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
    tickBlessings();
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
