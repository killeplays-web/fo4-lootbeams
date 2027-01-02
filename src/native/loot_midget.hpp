#pragma once
#include <RE/Fallout.h>
#include <RE/B/BGSLocation.h>
#include <RE/B/BGSLocationRefType.h>
#include <RE/S/SpecialRefData.h>
#include <RE/T/TESFile.h>
#include <RE/A/ActorEquipManager.h>
#include <RE/B/BGSObjectInstance.h>
#include <RE/I/ITEM_REMOVE_REASON.h>
#include <cstring>
#include <initializer_list>
#include <RE/A/AIProcess.h>
#include <RE/B/BSGeometry.h>
#include <RE/E/ExtraFactionChanges.h>
#include <RE/E/EnchantmentItem.h>
#include <RE/H/HighProcessData.h>
#include <F4SE/F4SE.h>
#include "lootbeams/settings.hpp"
#include "lootbeams/loot_midget.hpp"
#include "weapon_filter.hpp"
#include "native_launch.hpp"
#include <algorithm>
#include <array>
#include <map>
#include <mutex>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdint>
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
inline bool debug = false;
inline bool avoidFriendlyLocations = false;

// The output override belongs to this handle only. Never edit a shared descriptor.
inline void spatialCue(RE::TESFormID id, RE::NiPoint3 position, RE::TESFormID source) {
    auto audio = RE::BSAudioManager::GetSingleton();
    auto sound = RE::TESForm::GetFormByID<RE::BGSSoundDescriptorForm>(id);
    auto model = RE::TESForm::GetFormByID<RE::BGSSoundOutput>(0xABEF3);
    RE::BSSoundHandle voice{};
    if (!audio || !sound || !model || !audio->GetSoundHandle(voice,sound,0.f,0) || !voice.IsValid()) return;
    voice.SetOutputModel(model);
    if (!voice.SetPosition(position) || !voice.Play())
        REX::WARN("Loot Midget spatial sound {:08X} failed at {:08X}",id,source);
    else if (debug)
        REX::INFO("Loot Midget sound {:08X} at {:08X}",id,source);
}
inline std::array<unsigned, lootbeams::midget::sourceCount> chances{5, 5, 5, 5, 5};
inline unsigned sizePercent = 20;
inline Clock::time_point nextRegister{}, nextSinkRetry{}, nextCatalogRetry{};
inline bool catalogWarningIssued=false, deathRegistered=false, resetRegistered=false, quickLootRegistered=false, lockRegistered=false;
inline std::atomic_uint32_t hudTarget{0};
inline void registerSink();
struct Spawn {
    RE::ObjectRefHandle handle;
    RE::TESFormID id;
    unsigned scale;
    encounter::Point spot;
    std::string label;
    float age = 0, nextReport = 1.f;
    encounter::SpawnStability model{};
    RE::TESObjectWEAP* weapon{};
};
inline std::vector<Spawn> spawns;
struct SpawnBase {
    RE::TESNPC* npc;
    std::string label;
};
// Grouped by faction, so a faction with many records is not picked more often.
inline std::vector<std::vector<SpawnBase>> spawnGroups;
// Containers already used. Saved in the F4SE co-save, so clear() leaves it alone.
inline std::mutex openedMutex;
inline encounter::Ledger ledger;
inline std::unordered_set<RE::TESFormID> resetIDs;
inline std::atomic_bool resetsPending{false};
// IDs of owned actors between native placement and verification.
inline std::unordered_map<RE::TESFormID,unsigned> unverified;
#include "midget_burst.inc"
struct DeathSite {
    RE::TESFormID actor{}, cell{};
    RE::NiPoint3 origin{};
};
struct PendingDeath {
    DeathSite site;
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
inline std::unordered_map<std::uint32_t, PendingDeath> pendingDeaths;
inline std::unordered_set<std::uint32_t> processedDeaths;
inline std::vector<Launch> launches;
inline std::unordered_map<std::uint32_t, Clock::time_point> launchAudio;
inline std::unordered_map<RE::TESFormID,std::string> labels;
struct Reward {
    DeathSite site;
    RE::TESFormID base;
    RE::BSTSmartPointer<RE::ExtraDataList> extra;
    unsigned ordinal;
    bool enchant;
};
inline std::deque<Reward> rewards;
inline Clock::time_point nextReward{};
inline std::unordered_map<RE::TESFormID, RE::ObjectRefHandle> midgetHandles;
inline std::unordered_map<RE::TESFormID, std::uint32_t> pitchedVoiceSoundIDs;
inline constexpr float voiceFrequencyRatio = 1.20f;
inline std::vector<RE::TESObjectWEAP*> spawnWeapons, rangedWeapons;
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
    Clock::time_point deadline{};
};
inline std::vector<Blessing> blessings;
inline bool catalogReady = false;
inline std::mt19937 randomEngine{std::random_device{}()};

inline bool namedMidget(RE::Actor& actor) {
    if (!actor.extraList) return false;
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
inline std::optional<std::string> robotLabel(const RE::TESNPC& npc) {
    const auto label = lootbeams::midget::robotGroup(npc.GetFormID());
    if (label.empty()) return {};
    return std::string(label);
}
// Empty string: a humanoid that needs a faction match. No value: never used.
inline std::optional<std::string> raceLabel(RE::TESRace* form) {
    if (!form) return {};
    const auto race = form->GetFormID();
    auto editor = form->formEditorID.c_str();
    std::string id(editor ? editor : "");
    std::transform(id.begin(), id.end(), id.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (id.find("behemoth") != std::string::npos || id.find("child") != std::string::npos) return {};
    if (race == 0x1A009 || id.find("supermutant") != std::string::npos) return "Super Mutant";
    if (race == 0x6B4EC || race == 0xA96BF || id.find("feralghoul") != std::string::npos) return "Feral Ghoul";
    if (race == 0x10BD65 || race == 0xE8D09 || id.find("synthgen") != std::string::npos) return "Synth";
    if (race != 0x13746 && id != "humanrace" && id != "ghoulrace") return {};
    return "";
}
inline void buildSpawnList() {
    auto data = RE::TESDataHandler::GetSingleton();
    if (!data || !spawnGroups.empty()) return;
    std::map<std::string, std::vector<SpawnBase>> groups;
    for (auto npc : data->GetFormArray<RE::TESNPC>()) {
        if (!npc || npc->IsDeleted() || npc->IsUnique() || npc->IsEssential() || npc->IsProtected() ||
            npc->IsGhost() || npc->IsInvulnerable() ||
            npc->actorData.actorBaseFlags.any(RE::ACTOR_BASE_DATA::Flag::kIsChargenFacePreset)) continue;
        const auto name = npc->GetFullName();
        if (!name || !*name) continue;
        auto label = robotLabel(*npc);
        if (!label) label = raceLabel(npc->formRace);
        if (!label) continue;
        if (label->empty()) {
            for (const auto& known : knownFactions) {
                auto faction = data->LookupForm<RE::TESFaction>(known.id, known.plugin);
                if (faction && std::any_of(npc->factions.begin(), npc->factions.end(), [&](const auto& entry) {
                        return entry.faction == faction && entry.rank >= 0;
                    })) {
                    *label = known.label;
                    break;
                }
            }
        }
        if (!label->empty()) groups[*label].push_back({npc, *label});
    }
    for (auto& [label, bases] : groups) {
        REX::INFO("Loot Midget spawn list: {} x{}", label, bases.size());
        spawnGroups.push_back(std::move(bases));
    }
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
inline const char* spawnBlocker(RE::Actor& actor) {
    auto cell = actor.GetParentCell();
    if (!cell || !cell->IsAttached()) return "cell detached";
    if (actor.IsDisabled()) return "disabled";
    if (actor.GetFormFlags() & (1u << 21)) return "still loading";
    if (!actor.Get3D()) return "missing 3D root";
    auto process = actor.currentProcess;
    if (!process) return "missing AI process";
    if (!process->high) return "missing high process";
    if (!process->middleHigh) return "missing middle-high process";
    if (actor.inWrongProcessLevel) return "wrong process level";
    if (!actor.movementController) return "missing movement controller";
    if (!process->middleHigh->charController) return "missing character controller";
    if (actor.knockState) return "knocked down";
    // Synchronized animation alone does not hide the body. Skip equip while synchronized.
    if (actor.IsSwimming()) return "swimming";
    if (actor.DoGetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal) return "sitting or sleeping";
    return nullptr;
}
// Fallout4.esm PlayerEnemyFaction is hostile to PlayerFaction and has no
// crime tracking. Override only the newly created reference, never its NPC.
inline RE::TESFaction* playerEnemy() {
    auto data = RE::TESDataHandler::GetSingleton();
    return data ? data->LookupForm<RE::TESFaction>(0x106C2F, "Fallout4.esm") : nullptr;
}
inline bool isolated(RE::Actor& actor) {
    auto enemy = playerEnemy();
    auto npc = actor.GetNPC();
    if (!npc || !enemy || !actor.extraList || actor.GetCrimeTrackingFaction() ||
        !actor.IsInFaction(enemy)) return false;
    auto extra = actor.extraList->GetByType<RE::ExtraFactionChanges>();
    if (!extra || !extra->removeCrimeFaction || extra->crimeFaction) return false;
    for (auto& entry : extra->factionChanges) {
        if (entry.faction && entry.faction != enemy && entry.rank >= 0) return false;
    }
    for (auto& entry : npc->factions) {
        if (entry.faction && entry.faction != enemy && actor.IsInFaction(entry.faction)) return false;
    }
    return true;
}
inline bool configureBefore3D(RE::Actor& actor, unsigned target) {
    auto enemy = playerEnemy();
    auto npc = actor.GetNPC();
    if (!actor.IsCreated() || actor.IsDeleted() || actor.IsDisabled() || actor.Get3D() || !npc || !enemy ||
        npc->IsUnique() || npc->IsEssential() || npc->IsProtected() || npc->IsGhost() ||
        npc->IsInvulnerable() || actor.IsChild()) return false;
    if (!actor.extraList) actor.extraList.reset(new RE::ExtraDataList());
    // AE 1.11.240, ExtraDataList::SetCrimeFaction(nullptr) creates the
    // engine-owned faction extra and suppresses its inherited crime faction.
    using CrimeOverride = void (*)(RE::ExtraDataList*, RE::TESFaction*);
    static REL::Relocation<CrimeOverride> setCrime{REL::ID(2190524)};
    setCrime(actor.extraList.get(), nullptr);
    auto extra = actor.extraList->GetByType<RE::ExtraFactionChanges>();
    if (!extra) return false;
    auto& ranks = extra->factionChanges;
    ranks.clear();
    for (auto& entry : npc->factions) {
        if (entry.faction && entry.faction != enemy)
            ranks.push_back(RE::FACTION_RANK{entry.faction, -1});
    }
    ranks.push_back(RE::FACTION_RANK{enemy, 0});
    actor.AddChange(0x80000000u); // same reference change flag as Actor::SetFactionRank
    if (!isolated(actor)) return false;
    if (midget::shouldResize(actor.refScale,target)) actor.SetScale(target / 100.f);
    return actor.refScale == target;
}
inline bool bodyAttached(RE::NiAVObject& obj, unsigned& budget, bool robot, unsigned depth = 0) {
    if (!budget || depth > 24 || obj.GetAppCulled()) return false;
    --budget;
    if (auto geom = obj.IsGeometry()) {
        // Robot body parts may be rigid meshes attached to animated nodes.
        // Humanoids still need skinning so a floating weapon cannot pass.
        if (!std::isfinite(obj.world.scale) || obj.world.scale <= .001f) return false;
        return geom->skinInstance || (robot && std::isfinite(obj.worldBound.fRadius) &&
                                      obj.worldBound.fRadius > .01f);
    }
    if (auto node = obj.IsNode()) {
        for (auto& child : node->children) {
            if (child && bodyAttached(*child, budget, robot, depth + 1)) return true;
            if (!budget) break;
        }
    }
    return false;
}
inline bool publishName(RE::Actor& actor, const std::string& label) {
    if (!actor.extraList) return false;
    const auto display = label.empty() ? std::string(namePrefix) : std::string(namePrefix) + " - " + label;
    actor.extraList->SetOverrideName(display.c_str());
    return namedMidget(actor);
}
inline void tagMidget(RE::Actor& actor, const std::string& label) {
    auto id = actor.GetFormID();
    labels.insert_or_assign(id,label);
    midgetHandles.insert_or_assign(id,actor.GetHandle());
    // Per-reference only. Do not edit the NPC template or run the vanilla item generator.
    if (auto keyword = RE::TESForm::GetFormByID<RE::BGSKeyword>(0x001CF26C)) {
        if (!actor.HasKeywordHelper(keyword,nullptr)) actor.AddKeyword(keyword);
    }
    if (!publishName(actor,label)) REX::WARN("Loot Midget {:08X}: name pending",id);
}
inline bool nuclearWeapon(RE::TESObjectWEAP& weapon, const RE::ExtraDataList* extra = nullptr) {
    const auto& data = weaponfilter::instance(weapon,extra);
    if (midget::nuclearLauncher(weapon.GetFormID(), data.ammo ? data.ammo->GetFormID() : 0,
                               data.keywords && data.keywords->HasKeywordString("WeaponTypeFatman"))) return true;
    auto* base = &weapon;
    for (unsigned depth=0; base && depth<8; ++depth) {
        const auto ammo = base->weaponData.ammo;
        bool launcher = false;
        base->ForEachKeyword([&](RE::BGSKeyword* keyword) {
            if (keyword && (keyword->GetFormID() == 0x22575C || keyword->GetFormID() == 0x1C6BC4 ||
                            keyword->formEditorID == "WeaponTypeFatman")) launcher = true;
            return RE::BSContainer::ForEachResult::kContinue;
        });
        if (midget::nuclearLauncher(base->GetFormID(),ammo ? ammo->GetFormID() : 0,launcher)) return true;
        if (!base->weaponTemplate || base->weaponTemplate == base) break;
        base = base->weaponTemplate;
    }
    return false;
}
inline bool inheritedLauncher(RE::Actor& actor) {
    auto list = actor.inventoryList;
    if (!list) return false;
    RE::BSAutoReadLock guard(list->rwLock);
    for (auto& entry : list->data) {
        auto weapon = entry.object ? entry.object->As<RE::TESObjectWEAP>() : nullptr;
        if (!weapon) continue;
        for (auto stack = entry.stackData.get(); stack; stack = stack->nextStack.get())
            if (stack->GetCount() > 0 && nuclearWeapon(*weapon,stack->extra.get())) return true;
    }
    return false;
}
inline bool equipMidgetWeapon(RE::Actor& actor, RE::TESObjectWEAP* weapon) {
    if (!weapon || nuclearWeapon(*weapon) || actor.IsDead(false) || actor.IsDeleted() || actor.IsDisabled()) return false;
    if (!actor.GetInventoryObjectCount(weapon)) {
        actor.AddObjectToContainer(weapon, nullptr, 1, nullptr, RE::ITEM_REMOVE_REASON::kNone);
    }
    auto ammo = weapon->IsRangedWeapon() ? weapon->weaponData.ammo : nullptr;
    if (ammo && !actor.GetInventoryObjectCount(ammo)) {
        actor.AddObjectToContainer(ammo, nullptr, 200, nullptr, RE::ITEM_REMOVE_REASON::kNone);
    }
    auto manager = RE::ActorEquipManager::GetSingleton();
    if (!manager) return false;
    RE::BGSObjectInstance instance{weapon, nullptr};
    const bool equipped = manager->EquipObject(&actor, instance, 0, 1, nullptr,
                                                true, false, true, true, false);
    REX::INFO("Loot Midget {:08X}: random weapon {:08X}, ammo {} ({})",
              actor.GetFormID(), weapon->GetFormID(), ammo ? ammo->GetFormID() : 0,
              equipped ? "equipped" : "equip failed");
    return equipped;
}
inline void finish(RE::Actor& actor, RE::PlayerCharacter& player,
                   RE::TESObjectWEAP* rolledWeapon = nullptr) {
    midgetHandles.insert_or_assign(actor.GetFormID(), actor.GetHandle());
    pitchedVoiceSoundIDs.erase(actor.GetFormID());
    if (rolledWeapon && !equipMidgetWeapon(actor, rolledWeapon)) {
        REX::WARN("Loot Midget {:08X}: continuing without a random weapon after equip failure",
                  actor.GetFormID());
    }
    if (auto av = RE::ActorValue::GetSingleton(); av && av->speedMult) {
        auto speed = av->speedMult;
        // Avoid stacking with an existing temporary speed bonus.
        const float current = actor.GetModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, *speed);
        if (current < 100.f) {
            actor.ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, *speed, 100.f - current);
        }
    }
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
    REX::INFO("Loot Midget created: {:08X}, difficulty {}, health x{:.2f}, damage x{:.2f}",
              actor.GetFormID(), difficulty, multipliers.health, multipliers.damage);
}
inline auto counts = lootbeams::midget::dropCounts;
inline unsigned ammoCount = 2, armorChance = 0, force = 8, spin = 6;
inline LootOptions::Forms additionalBases, excludedBases;
inline bool restricted(const char* text) {
    return text && *text && midget::restrictedLabel(text);
}
template<class T>
bool ordinary(T& item, const midget::Distribution& distribution) {
    auto id = item.GetFormID();
    if ((!distribution.ordinary.contains(id) && !distribution.first.contains(id)) ||
        options.blocked.contains(id) || excludedBases.contains(id) ||
        item.IsDeleted() || item.IsCreated() || !item.GetPlayable(nullptr) ||
        restricted(item.GetFullName()) || restricted(item.GetFormEditorID())) return false;
    // Use the source file, not the final override plugin. This also catches
    // localized X-02 records when the game did not retain their editor ID.
    auto file = item.GetFile(0);
    const auto effect = item.GetBaseEnchanting();
    if (!file || midget::restrictedLabel(file->GetFilename()) ||
        !distribution.allows(id,file->GetFilename(),std::is_same_v<T,RE::TESObjectWEAP>,
                             effect ? effect->GetFormID() : 0)) return false;
    if constexpr (requires { item.GetModel(); }) {
        if (restricted(item.GetModel())) return false;
    }
    bool reject = false;
    item.ForEachKeyword([&](RE::BGSKeyword* keyword) {
        if (!keyword) return RE::BSContainer::ForEachResult::kContinue;
        if (auto label = keyword->formEditorID.c_str(); label && midget::restrictedKeyword(keyword->GetFormID(),label))
            reject = true;
        if constexpr (std::is_same_v<T,RE::TESObjectARMO>) {
            if ((keyword->GetFormID() == 0x0004D8A1 || keyword->formEditorID == "ArmorTypePower") &&
                !midget::standardPowerPiece(id)) reject = true;
        }
        return RE::BSContainer::ForEachResult::kContinue;
    });
    return !reject;
}
inline void buildCatalog() {
    if (catalogReady) return;
    auto data = RE::TESDataHandler::GetSingleton();
    if (!data) return;
    spawnWeapons.clear();
    rangedWeapons.clear();
    epicWeapons.clear();
    rareWeapons.clear();
    meleeWeapons.clear();
    armorForms.clear();
    epicMelee.clear();
    rareMelee.clear();
    epicArmor.clear();
    rareArmor.clear();
    // Require distribution evidence. Include script injections and plugin
    // overrides, never fall back to enumerating every playable quest item.
    midget::Distribution distribution;
    distribution.ordinary = additionalBases;
    for (auto* list : data->GetFormArray<RE::TESLevItem>()) {
        if (!list || list->IsDeleted() || restricted(list->GetFormEditorID())) continue;
        auto add = [&](const RE::LEVELED_OBJECT* entry, bool injected) {
            if (!entry || !entry->form) return;
            if (!entry->form->As<RE::TESObjectWEAP>() && !entry->form->As<RE::TESObjectARMO>()) return;
            distribution.observe(entry->form->GetFormID(),list->GetFormID(),injected);
        };
        if (list->leveledLists)
            for (unsigned j=0; j<static_cast<std::uint8_t>(list->baseListCount); ++j)
                add(&list->leveledLists[j],false);
        if (list->scriptAddedLists)
            for (unsigned j=0; j<static_cast<std::uint8_t>(list->scriptListCount); ++j)
                add(list->scriptAddedLists[j],true);
    }
    for (auto* weapon : data->GetFormArray<RE::TESObjectWEAP>()) {
        if (!weapon || weapon->weaponTemplate || !ordinary(*weapon, distribution) || weapon->IsBoundWeapon() || weapon->IsEmbeddedWeapon() ||
            !weaponfilter::eligible(*weapon, nullptr, true)) {
            continue;
        }
        if ((weapon->IsMeleeWeapon() || (weapon->IsRangedWeapon() && weapon->weaponData.ammo)) &&
            !nuclearWeapon(*weapon)) spawnWeapons.push_back(weapon);
        if (weapon->IsMeleeWeapon()) {
            meleeWeapons.push_back(weapon);
            if (debug) REX::INFO("Loot Midget catalog melee {:08X}",weapon->GetFormID());
            auto rating = ::classify(weapon, nullptr);
            if (rating && rating->tier == Tier::epic) epicMelee.push_back(weapon);
            if (rating && rating->tier == Tier::rare) rareMelee.push_back(weapon);
        }
        if (weapon->IsRangedWeapon() && weapon->weaponData.ammo) {
            rangedWeapons.push_back(weapon);
            if (debug) REX::INFO("Loot Midget catalog ranged {:08X}",weapon->GetFormID());
            auto rating = ::classify(weapon, nullptr);
            if (rating && rating->tier == Tier::epic) epicWeapons.push_back(weapon);
            if (rating && rating->tier == Tier::rare) rareWeapons.push_back(weapon);
        }
    }
    for (auto* armor : data->GetFormArray<RE::TESObjectARMO>()) {
        if (!armor || armor->armorTemplate || !ordinary(*armor, distribution) || !droppableArmor(*armor)) continue;
        armorForms.push_back(armor);
        if (debug) REX::INFO("Loot Midget catalog armor {:08X} [{}] value {}",armor->GetFormID(),armor->GetFullName(),armor->armorData.value);
        // Same protection and value bands as player-visible armor ratings.
        const auto tier = ::armorRating(*armor,nullptr,nullptr).tier;
        if (tier == Tier::epic) epicArmor.push_back(armor);
        if (tier == Tier::rare) rareArmor.push_back(armor);
    }
    catalogReady = true;
    REX::INFO("Loot Midget catalog: {} ranged, {} epic, {} rare, {} melee, {} armor",
              rangedWeapons.size(), epicWeapons.size(), rareWeapons.size(), meleeWeapons.size(),
              armorForms.size());
    REX::INFO("Loot Midget pools: {} spawn weapons, armor {} epic / {} rare",
              spawnWeapons.size(),epicArmor.size(),rareArmor.size());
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
    if (!mod || depth > 6 || ruleLegendaryMods.contains(mod->GetFormID())) return;
    auto pointKey = RE::BGSKeyword::GetTypedKeywordByIndex(RE::KeywordType::kAttachPoint, mod->attachPoint.keywordIndex);
    if (pointKey && pointKey->formEditorID == "ap_Legendary") return;
    // Mod::GetData has relocation ID 0 in the pinned CommonLib. Only the
    // inherited attachment list is needed, just as for template combinations.
    RE::BGSMod::Container::Data data{};
    static_cast<const RE::BGSMod::Container&>(*mod).GetData(&data);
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
    if (::legendary(extra)) { delete extra; return false; }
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
    // The pinned library's generic form packer emits the two-argument
    // CreateObject call at slot 0x16. On AE 1.11.240 that slot requires
    // a properties map and a third argument (the output pointer in R9).
    // Resolve the ObjectReference before dispatch, using the actual
    // no-properties slot, and never pass a raw form to PackVariable.
    using ScriptObject = RE::BSTSmartPointer<RE::BSScript::Object>;
    const auto& handles = vm->GetObjectHandlePolicy();
    const auto itemHandle = handles.GetHandleForObject(
        RE::BSScript::GetVMTypeID<RE::TESObjectREFR>(), &item);
    if (itemHandle == handles.EmptyHandle()) return false;
    constexpr auto type = "ObjectReference";
    ScriptObject target;
    if (!vm->FindBoundObject(itemHandle, type, false, target, false)) {
        const auto base = REX::FModule::GetExecutingModule().GetBaseAddress();
        RE::BSScript::IVirtualMachine* machine = std::addressof(*vm);
        const auto slots = *reinterpret_cast<const std::uintptr_t* const*>(machine);
        if (!slots || slots[0x17] != base + 0x2119930) {
            REX::WARN("Loot Midget: unexpected VM CreateObject slot; skipping {:08X}", item.GetFormID());
            return false;
        }
        using Create = bool (*)(RE::BSScript::IVirtualMachine*, const RE::BSFixedString&, ScriptObject&);
        ScriptObject created;
        const RE::BSFixedString className{type};
        if (!reinterpret_cast<Create>(slots[0x17])(machine, className, created) || !created)
            return false;
        vm->GetObjectBindPolicy().BindObject(created, itemHandle);
        if (!vm->FindBoundObject(itemHandle, type, false, target, false)) return false;
    }
    if (!target) return false;
    const bool sent = vm->DispatchMethodCall(*handle, legendaryScript, "AddLegendaryMod",
        [target](RE::BSScrapArray<RE::BSScript::Variable>& out) {
            // The two optional FormLists are Papyrus None.
            RE::BSScrapArray<RE::BSScript::Variable> args{std::size_t{3}};
            args.at(0) = target;
            args.at(1) = nullptr;
            args.at(2) = nullptr;
            out = std::move(args);
            return true;
        }, RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor>{});
    if (sent) REX::INFO("Loot Midget legendary request queued for {:08X}", item.GetFormID());
    return sent;
}
inline void tickBlessings() {
    const auto now = Clock::now();
    for (auto it = blessings.begin(); it != blessings.end();) {
        if (now < it->due) {
            ++it;
            continue;
        }
        auto ref = it->handle.get();
        if (!ref || ref->IsDeleted() || ref->IsDisabled() || !ref->GetParentCell()) {
            it = blessings.erase(it);
            continue;
        }
        if (::legendary(ref->extraList.get())) {
            REX::INFO("Loot Midget legendary effect confirmed on {:08X}", ref->GetFormID());
            it = blessings.erase(it);
        } else if (!it->calls && requestLegendary(*ref)) {
            ++it->calls;
            // A queued call can still be running. Poll until confirmed, never queue it twice.
            it->due = now + 50ms;
            it->deadline = now + 6s;
            ++it;
        } else if (it->calls && now < it->deadline) {
            it->due = now + 50ms;
            ++it;
        } else {
            REX::WARN("Loot Midget: legendary effect unconfirmed on {:08X}; accepted calls {}",
                      ref->GetFormID(), it->calls);
            it = blessings.erase(it);
        }
    }
}
template <class T>
RE::TESBoundObject* pickFrom(const std::vector<T*>& pool, const std::unordered_set<RE::TESFormID>& used,
                             const std::vector<RE::BGSMod::Attachment::Mod*>* legendarySlotFor, bool allowPower = true) {
    for (unsigned attempt = 0; !pool.empty() && attempt < 128; ++attempt) {
        auto item = pool[randomIndex(static_cast<unsigned>(pool.size()))];
        if (!item || used.contains(item->GetFormID()) ||
            used.contains(midget::rewardFamily(item->GetFormID()))) continue;
        if (!allowPower && midget::standardPowerPiece(item->GetFormID())) continue;
        if (legendarySlotFor && !hasLegendarySlot(*item, *legendarySlotFor)) continue;
        return item;
    }
    return nullptr;
}
// Armor is opt-in for legendary rewards. Never substitute armor for a failed weapon roll.
inline RE::TESBoundObject* pickDrop(unsigned tier, const std::unordered_set<RE::TESFormID>& used, bool allowPower) {
    std::array<unsigned, 3> order{0, 1, 2};
    if (tier == 0) {
        if (randomIndex(2)) std::swap(order[0],order[1]);
        if (armorChance && randomIndex(100) < armorChance)
            if (auto armor = pickFrom(armorForms, used, &legendaryArmorMods, allowPower)) return armor;
    } else std::shuffle(order.begin(), order.end(), randomEngine);
    for (auto category : order) {
        RE::TESBoundObject* item = nullptr;
        // An empty epic gun or melee pool must not redirect every roll to
        // armor. Keep the chosen category and use epic upgrade odds.
        if (category == 0) {
            item = pickFrom(tier == 0 ? rangedWeapons : tier == 1 ? epicWeapons : rareWeapons, used,
                            tier == 0 ? &legendaryMods : nullptr);
            if (!item && tier == 1) item = pickFrom(rareWeapons, used, nullptr);
        } else if (category == 1) {
            item = pickFrom(tier == 0 ? meleeWeapons : tier == 1 ? epicMelee : rareMelee, used,
                            tier == 0 ? &legendaryMods : nullptr);
            if (!item && tier == 1) item = pickFrom(rareMelee, used, nullptr);
        } else {
            if (tier) item = pickFrom(tier == 1 ? epicArmor : rareArmor, used, nullptr, allowPower);
        }
        if (item) return item;
    }
    return nullptr;
}
inline void schedule(const DeathSite& site, RE::TESBoundObject* item, unsigned quantity,
                     RE::ExtraDataList* extra, unsigned ordinal, bool enchant = false) {
    RE::BSTSmartPointer<RE::ExtraDataList> owned{extra ? extra : new RE::ExtraDataList()};
    owned->SetCount(static_cast<std::int16_t>(quantity));
    rewards.push_back({site,item->GetFormID(),std::move(owned),ordinal,enchant});
}
// Generated rewards are new world references. Never touch corpse stacks or retry
// an ambiguous engine creation. A ragdoll can disappear without taking the pack.
inline void emitReward(Clock::time_point now) {
    if (rewards.empty() || now < nextReward || !launches.empty()) return;
    auto data = RE::TESDataHandler::GetSingleton();
    if (!data) return;
    // LegendaryItemQuestScript is a shared quest. Allow only one in-flight roll.
    // A detached cell must not block new rewards in other encounters.
    RE::TESObjectCELL* cell = nullptr;
    auto it = std::find_if(rewards.begin(),rewards.end(),[&](const Reward& r){
        if (r.enchant && !blessings.empty()) return false;
        cell = RE::TESForm::GetFormByID<RE::TESObjectCELL>(r.site.cell);
        return cell && cell->IsAttached();
    });
    if (it == rewards.end()) return;
    Reward reward = std::move(*it);
    rewards.erase(it);
    nextReward = now + 240ms;
    auto base = RE::TESForm::GetFormByID(reward.base);
    RE::TESBoundObject* item = nullptr;
    if (base) {
        item = base->As<RE::TESObjectWEAP>();
        if (!item) item = base->As<RE::TESObjectARMO>();
        if (!item) item = base->As<RE::TESAmmo>();
    }
    if (!item) return;
    const float angle = float(reward.ordinal) * 2.39996323f;
    RE::NEW_REFR_DATA request{};
    request.object = item;
    request.extra = reward.extra;
    request.interior = cell->IsInterior() ? cell : nullptr;
    request.world = cell->IsInterior() ? nullptr : cell->worldSpace;
    request.location = reward.site.origin;
    request.location.x += 10.f * std::cos(angle);
    request.location.y += 10.f * std::sin(angle);
    request.location.z += 52.f;
    request.direction = {0.f,0.f,angle};
    request.clearStillLoadingFlag = true;
    const auto mods = deathdrop::attachments(reward.extra.get());
    auto handle = data->CreateReferenceAtLocation(request);
    auto ref = handle.get();
    if (!ref || ref->GetObjectReference() != item) {
        REX::WARN("Loot Midget {:08X}: reward {:08X} not verified, no duplicate",reward.site.actor,reward.base);
        return;
    }
    if (deathdrop::attachments(ref->extraList.get()) != mods)
        REX::WARN("Loot Midget {:08X}: reward {:08X} parts changed",reward.site.actor,ref->GetFormID());
    deathdrop::droppedHandles.push_back(handle);
    launchAudio[handle.get_handle()] = now + 5s;
    if (reward.enchant) blessings.push_back({handle,now});
    launches.push_back({handle,.24f*std::cos(angle),.24f*std::sin(angle),now+35ms,now+1800ms});
}
inline bool dropMidgetPack(const DeathSite& site) {
    buildCatalog();
    refreshLegendaryMods();
    if (rangedWeapons.empty()) {
        REX::WARN("Loot Midget {:08X}: weapon catalog is empty; nothing generated", site.actor);
        return false;
    }
    unsigned ordinal = 0;
    std::unordered_set<RE::TESFormID> used;
    // Avoid even a random reward matching a weapon still on the corpse.
    if (auto actor = RE::TESForm::GetFormByID<RE::Actor>(site.actor); actor && actor->inventoryList) {
        auto list = actor->inventoryList;
        RE::BSAutoReadLock lock(list->rwLock);
        for (auto& item : list->data) {
            if (item.object && item.object->IsWeapon()) used.insert(item.object->GetFormID());
        }
    }
    bool allowPower = midget::powerBudget(randomIndex(100));
    unsigned scheduled = 0;
    // Exclusions last for this pack only. Never silently replace legendary
    // rolls with lower tiers when a template produces a unique/pre-modded item.
    std::vector<RE::TESAmmo*> gunAmmo;
    for (unsigned tier = 0; tier < counts.size(); ++tier) {
        for (unsigned i = 0; i < counts[tier]; ++i) {
            RE::TESBoundObject* item = nullptr;
            RE::ExtraDataList* extra = nullptr;
            for (unsigned attempt = 0; attempt < 5; ++attempt) {
                item = pickDrop(tier, used, allowPower);
                // Rare bases with epic upgrade odds can still roll epic after
                // assembly, even when no unmodified base reaches that band.
                if (!item && tier == 1) {
                    item = pickDrop(2, used, allowPower);
                    if (item && debug) REX::INFO("Loot Midget {:08X}: empty epic pool, upgrading rare base {:08X}",
                                               site.actor,item->GetFormID());
                }
                if (!item) break;
                used.insert(item->GetFormID());
                extra = rolledExtra(*item,tier);
                if (!::legendary(extra)) break;
                REX::WARN("Loot Midget rejected pre-enchanted base {:08X}", item->GetFormID());
                delete extra;
                extra = nullptr;
            }
            if (!item || !extra) {
                REX::WARN("Loot Midget {:08X}: no eligible reward for tier {}",site.actor,tier);
                continue;
            }
            used.insert(midget::rewardFamily(item->GetFormID()));
            if (midget::standardPowerPiece(item->GetFormID())) allowPower = false;
            if (debug) REX::INFO("Loot Midget {:08X}: reward {} tier {} base {:08X}",
                                 site.actor,scheduled,tier,item->GetFormID());
            ++scheduled;
            // Read the ammo from the modded instance: a receiver can change it.
            RE::TESAmmo* ammo = nullptr;
            if (auto weapon = item->As<RE::TESObjectWEAP>(); weapon && weapon->IsRangedWeapon()) {
                ammo = weaponfilter::instance(*weapon, extra).ammo;
            }
            schedule(site,item,1,extra,ordinal++,tier == 0);
            if (ammo && std::find(gunAmmo.begin(), gunAmmo.end(), ammo) == gunAmmo.end()) {
                gunAmmo.push_back(ammo);
            }
        }
    }
    // Match ammunition to the dropped guns where possible.
    std::shuffle(gunAmmo.begin(), gunAmmo.end(), randomEngine);
    if (gunAmmo.empty()) {
        auto weapon = rangedWeapons[randomIndex(static_cast<unsigned>(rangedWeapons.size()))];
        if (weapon && weapon->weaponData.ammo) gunAmmo.push_back(weapon->weaponData.ammo);
    }
    for (unsigned i = 0; i < ammoCount && !gunAmmo.empty(); ++i) {
        auto ammo = gunAmmo[i % gunAmmo.size()];
        const auto range = lootbeams::midget::ammoRange(ammo->value);
        const auto quantity = std::uniform_int_distribution<unsigned>(range.low, range.high)(randomEngine);
        schedule(site,ammo,quantity,nullptr,ordinal++);
    }
    REX::INFO("Loot Midget {:08X}: {} tiered items selected plus ammo", site.actor, scheduled);
    return true;
}
inline void queueSite(DeathSite site) {
    if (!site.actor || !site.cell || processedDeaths.contains(site.actor) ||
        !std::isfinite(site.origin.x) || !std::isfinite(site.origin.y) || !std::isfinite(site.origin.z)) return;
    const auto now = Clock::now();
    if (pendingDeaths.try_emplace(site.actor,PendingDeath{site,now,now+30s}).second)
        REX::INFO("Loot Midget {:08X}: captured kill at ({:.1f},{:.1f},{:.1f})",site.actor,
                  site.origin.x,site.origin.y,site.origin.z);
}
inline void queueDeath(RE::Actor& actor) {
    if (auto cell = actor.GetParentCell()) queueSite({actor.GetFormID(),cell->GetFormID(),actor.GetPosition()});
}
// Keeps voice pitch and tracking for midgets already in a loaded save.
inline void registerMidgets() {
    auto processes = RE::ProcessLists::GetSingleton();
    if (!processes) return;
    for (auto handle : processes->highActorHandles) {
        auto actor = handle.get();
        if (actor && !actor->IsDead(false) && namedMidget(*actor)) {
            midgetHandles.try_emplace(actor->GetFormID(), actor->GetHandle());
        }
    }
}
#include "midget_planning.inc"
// AE 1.11.240: GameScript::BasicEventHandler's TESResetEvent sink
// (+0x170) registers via 0x52DFE0. Sender 0x52E040 passes one smart
// reference to the dispatcher after the cell's per-reference reset.
struct SourceReset { RE::NiPointer<RE::TESObjectREFR> reference; };
static_assert(sizeof(SourceReset) == 8);
class ResetSink final : public RE::BSTEventSink<SourceReset> {
  public:
    RE::BSEventNotifyControl ProcessEvent(const SourceReset& event,
                                          RE::BSTEventSource<SourceReset>*) override {
        if (event.reference) {
            const auto id = event.reference->GetFormID();
            std::lock_guard lock(openedMutex);
            if (ledger.reset(id)) {
                hudTarget = 0;
                resetIDs.insert(id);
                resetsPending = true;
            }
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};
inline ResetSink resetSink;
// Callbacks copy only a handle or an ID. Resolve and inspect the live lock
// on the game task thread, outside the event dispatcher and inventory locks.
class QuickLootSink final : public RE::BSTEventSink<RE::QuickContainerStateEvent> {
  public:
    RE::BSEventNotifyControl ProcessEvent(const RE::QuickContainerStateEvent& event,
            RE::BSTEventSource<RE::QuickContainerStateEvent>*) override {
        const auto e = epoch.load();
        const auto& state = event.optionalValue;
        if (weaponui::enabled) {
            RE::ObjectRefHandle owner{};
            if (session && state && !state->isLocked && state->containerRef)
                owner = state->inventoryRef ? state->inventoryRef : state->containerRef;
            weaponui::target(owner);
        }
        if (!session || !state || state->isLocked || !state->containerRef ||
            (static_cast<RE::QuickContainerMode>(state->mode.get()) != RE::QuickContainerMode::kLoot &&
             static_cast<RE::QuickContainerMode>(state->mode.get()) != RE::QuickContainerMode::kStealing)) {
            hudTarget = 0;
            return RE::BSEventNotifyControl::kContinue;
        }
        auto handle = state->containerRef;
        const auto key = handle.get_handle();
        if (encounter::hudOpened(hudTarget.exchange(key), key)) {
            if (auto tasks = F4SE::GetTaskInterface()) {
                tasks->AddTask([handle,e]() mutable {
                    if (!session || epoch.load() != e || !enabled) return;
                    tryPrompt(handle, Clock::now()+900ms);
                });
            }
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};
inline QuickLootSink quickLootSink;

// TESLockChangedEvent carries a single NiPointer (AE sender 0x52D650).
struct LockChange { RE::NiPointer<RE::TESObjectREFR> reference; };
static_assert(sizeof(LockChange) == 8);
class LockSink final : public RE::BSTEventSink<LockChange> {
  public:
    RE::BSEventNotifyControl ProcessEvent(const LockChange& change,
                                          RE::BSTEventSource<LockChange>*) override {
        const auto e = epoch.load();
        if (session && change.reference) {
            const auto id = change.reference->GetFormID();
            if (auto tasks = F4SE::GetTaskInterface()) {
                tasks->AddTask([id,e]() {
                    if (session && epoch.load() == e && enabled)
                        onContainer(id, encounter::Trigger::lockChanged);
                });
            }
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};
inline LockSink lockSink;

// Exact 1.11.240 only (checked at plugin load). Verify code and static
// storage before subscribing. Never create a second copy of a game source.
inline bool matchesCode(std::uintptr_t address, std::initializer_list<unsigned char> bytes) {
    return std::memcmp(reinterpret_cast<const void*>(address), bytes.begin(), bytes.size()) == 0;
}
inline void registerContainerSinks() {
    const auto base = REX::FModule::GetExecutingModule().GetBaseAddress();
    // BasicEventHandler +0x138 and +0x170 use these lock and reset source getters.
    if (!lockRegistered && matchesCode(base + 0x532260,
        {0x48,0x83,0xec,0x28,0x65,0x48,0x8b,0x04,0x25,0x58,0,0,0,0x8b,0x0d,0xa5,0x0d,0x94,0x03})) {
        using Getter = RE::BSTEventSource<LockChange>* (*)();
        if (auto src = reinterpret_cast<Getter>(base + 0x532260)()) {
            src->RegisterSink(&lockSink);
            lockRegistered = true;
            REX::INFO("Loot Midget lock-change listener registered");
        }
    }
    if (!resetRegistered && matchesCode(base + 0x532E90,
        {0x48,0x83,0xec,0x28,0x65,0x48,0x8b,0x04,0x25,0x58,0,0,0,0x8b,0x0d,0x75,0x01,0x94,0x03})) {
        using Getter = RE::BSTEventSource<SourceReset>* (*)();
        if (auto src = reinterpret_cast<Getter>(base + 0x532E90)()) {
            src->RegisterSink(&resetSink);
            resetRegistered = true;
            REX::INFO("Loot Midget container-reset listener registered");
        }
    }
    // QuickContainerStateEvent publishes the HUD state itself. OpenContainerMenuEventData
    // is also used by the full transfer menu. Publisher 0xA0C240 dispatches at +0x10.
    if (!quickLootRegistered && matchesCode(base + 0xA0C24A, {0x48,0x8b,0x3d,0x07,0xcc,0x86,0x02}) &&
        matchesCode(base + 0xA0C308, {0x48,0x8d,0x4f,0x10,0x48,0x8b,0xd6})) {
        const auto source = *reinterpret_cast<const std::uintptr_t*>(base + 0x3278E58);
        if (source == base + 0x3278EE0 &&
            *reinterpret_cast<const std::uintptr_t*>(source) == base + 0x2532770) {
            auto src = reinterpret_cast<RE::BSTEventSource<RE::QuickContainerStateEvent>*>(source + 0x10);
            src->RegisterSink(&quickLootSink);
            quickLootRegistered = true;
            REX::INFO("Loot Midget QuickLoot HUD state listener registered");
        }
    }
    static bool warned = false;
    if (session && enabled && !warned && (!quickLootRegistered || !lockRegistered || !resetRegistered)) {
        warned = true;
        REX::WARN("Loot Midget listeners pending: HUD {} lock {} reset {}. Retrying.",
                  quickLootRegistered, lockRegistered, resetRegistered);
    }
}
inline constexpr std::uint32_t openedRecord = 'OPEN', retryRecord = 'RTRY';
inline constexpr std::uint32_t wonRecord = 'WON1', missRecord = 'MISS', pendingRecord = 'PEND';
inline void saveOpened(const F4SE::SerializationInterface* io) {
    std::lock_guard lock(openedMutex);
    if (io->OpenRecord(openedRecord,1)) {
        for (auto id : ledger.opened) io->WriteRecordData(id);
    }
    for (auto type : {wonRecord,missRecord}) {
        if (!io->OpenRecord(type,1)) continue;
        for (auto [id,won] : ledger.rolls) if (won == (type == wonRecord)) io->WriteRecordData(id);
    }
    const auto retry = ledger.savedRetry();
    if (retry && io->OpenRecord(retryRecord,1)) io->WriteRecordData(retry);
    if (io->OpenRecord(pendingRecord,1)) {
        for (auto [id,scale] : unverified) {
            io->WriteRecordData(id);
            io->WriteRecordData(scale);
        }
    }
}
inline void loadOpened(const F4SE::SerializationInterface* io) {
    std::lock_guard lock(openedMutex);
    ledger = {};
    resetIDs.clear();
    resetsPending = false;
    unverified.clear();
    std::uint32_t type = 0, version = 0, length = 0;
    std::uint32_t retry = 0;
    bool missingActor = false;
    while (io->GetNextRecordInfo(type, version, length)) {
        if (type == retryRecord && version == 1 && length == sizeof(retry)) {
            std::uint32_t token = 0;
            if (io->ReadRecordData(token) == sizeof(token)) {
                if (token == 1) retry = 1;
                else if (token >= 0xFF000000) {
                    auto resolved = io->ResolveFormID(token);
                    retry = resolved && *resolved >= 0xFF000000 ? *resolved : 1;
                }
            }
            continue;
        }
        if (version != 1 || (type != openedRecord && type != wonRecord &&
            type != missRecord && type != pendingRecord)) continue;
        unsigned stride = type == pendingRecord ? 8 : 4;
        for (unsigned i=0; i<length/stride; ++i) {
            std::uint32_t id = 0, scale = 0;
            if (io->ReadRecordData(id) != sizeof(id)) break;
            if (type == pendingRecord && io->ReadRecordData(scale) != sizeof(scale)) break;
            auto resolved = io->ResolveFormID(id);
            if (!resolved) {
                if (type == pendingRecord) missingActor = true;
                continue;
            }
            if (type == pendingRecord) {
                if (*resolved >= 0xFF000000 && unverified.size() < encounter::maxPrepared)
                    unverified[*resolved] = scale;
            } else if (type == openedRecord) ledger.opened.insert(*resolved);
            else ledger.rolls[*resolved] = type == wonRecord;
        }
    }
    if (!retry && missingActor) retry = 1;
    ledger.restoreRetry(retry,unverified.contains(retry));
}
inline void revertOpened(const F4SE::SerializationInterface*) {
    std::lock_guard lock(openedMutex);
    ledger = {};
    resetIDs.clear();
    resetsPending = false;
    unverified.clear();
}
inline void registerSerialization() {
    if (auto io = F4SE::GetSerializationInterface()) {
        io->SetUniqueID('LBMG');
        io->SetSaveCallback(saveOpened);
        io->SetLoadCallback(loadOpened);
        io->SetRevertCallback(revertOpened);
    } else {
        REX::WARN("Loot Midget: no serialization, used containers will not persist");
    }
}
inline void loadConfig(const settings::Values& values) {
    counts[0] = static_cast<unsigned>(settings::number(values, "lootmidget:iLegendaryDrops", 2, 0, 5));
    armorChance = static_cast<unsigned>(settings::number(values, "lootmidget:iLegendaryArmor", 0, 0, 100));
    counts[1] = static_cast<unsigned>(settings::number(values, "lootmidget:iEpicDrops", 3, 0, 5));
    counts[2] = static_cast<unsigned>(settings::number(values, "lootmidget:iRareDrops", 3, 0, 5));
    ammoCount = static_cast<unsigned>(settings::number(values, "lootmidget:iAmmoDrops", 2, 0, 5));
    force = static_cast<unsigned>(settings::number(values, "lootmidget:iDropForce", 8, 0, 20));
    spin = static_cast<unsigned>(settings::number(values, "lootmidget:iDropSpin", 6, 0, 12));
    burst::sizePct = static_cast<unsigned>(settings::number(values, "lootmidget:iBurstSize", 225, 50, 400));
    burst::durationMs = static_cast<unsigned>(settings::number(values, "lootmidget:iBurstTime", 2100, 500, 4000));
    LootOptions::readForms(values, "lootmidget:sadditionalbases", additionalBases);
    LootOptions::readForms(values, "lootmidget:sexcludedbases", excludedBases);
    catalogReady = false;
    burst::enabled = settings::number(values, "lootmidget:bMidgetBurst", 1, 0, 1) != 0;
    REX::INFO("Loot Midget spawn burst: {}", burst::enabled ? "enabled" : "disabled");
    avoidFriendlyLocations = settings::number(values, "lootmidget:bAvoidFriendlyLocations", 0, 0, 1) != 0;
    enabled = settings::number(values, "lootmidget:bLootMidgets", 0, 0, 1) != 0;
    constexpr std::array<const char*, lootbeams::midget::sourceCount> keys{
        "lootmidget:iChanceDresser", "lootmidget:iChanceAmmo", "lootmidget:iChanceTrash",
        "lootmidget:iChanceMailbox", "lootmidget:iChanceOther"};
    for (std::size_t i = 0; i < keys.size(); ++i) {
        chances[i] = static_cast<unsigned>(settings::number(values, keys[i], 5, 0, 100));
    }
    sizePercent = static_cast<unsigned>(settings::number(values, "lootmidget:iLootMidgetSize", 20, 20, 100));
    debug = settings::number(values, "main:bDebugLog", 0, 0, 1) != 0;
    if (!enabled) { clearPlans(); burst::clear(); }
    REX::INFO("Loot Midgets: {}, QuickLoot/unlock dresser/ammo/trash/mailbox/other {}/{}/{}/{}/{}%, size {}%", enabled ? "enabled" : "disabled",
              chances[0], chances[1], chances[2], chances[3], chances[4], sizePercent);
}
inline void clear() {
    session = false;
    ++epoch;
    spawns.clear();
    clearPlans();
    burst::clear();
    nextRegister = {};
    pendingDeaths.clear();
    processedDeaths.clear();
    launches.clear();
    rewards.clear();
    labels.clear();
    launchAudio.clear();
    nextReward = {};
    blessings.clear();
    midgetHandles.clear();
    pitchedVoiceSoundIDs.clear();
}
inline void begin(const settings::Values& values) {
    clear();
    loadConfig(values);
    buildCatalog();
    buildSpawnList();
    nextSinkRetry = {};
    registerSink();
    {
        std::lock_guard lock(openedMutex);
        std::erase_if(unverified, [](auto& entry) {
            auto actor = RE::TESForm::GetFormByID<RE::Actor>(entry.first);
            if (!actor || actor->IsDeleted() || !actor->IsCreated()) {
                ledger.finish(entry.first,false);
                return true;
            }
            if (!isolated(*actor)) {
                // Do not generate a second actor if ownership cannot be confirmed.
                const bool owned = namedMidget(*actor);
                if (owned) discard(*actor, entry.first, "old pending faction state");
                ledger.finish(entry.first,!owned);
                return true;
            }
            std::string label;
            for (auto& group : spawnGroups) {
                for (auto& base : group) if (base.npc == actor->GetNPC()) label = base.label;
            }
            spawns.push_back({actor->GetHandle(),entry.first,entry.second,point(actor->GetPosition()),label});
            return false;
        });
    }
    session = true;
}
inline void tick() {
    if (!session) return;
    registerSink();
    auto now = Clock::now();
    if (enabled && now>=nextCatalogRetry) {
        nextCatalogRetry=now+5s;
        if (!catalogReady) buildCatalog();
        const auto previousGroups=spawnGroups.size();
        if (spawnGroups.empty()) buildSpawnList();
        if (catalogReady && !spawnGroups.empty()) {
            if (previousGroups==0 || catalogWarningIssued)
                REX::INFO("Loot Midget catalog ready: {} factions, {} ranged and {} melee weapons",
                          spawnGroups.size(),rangedWeapons.size(),meleeWeapons.size());
            catalogWarningIssued=false;
        } else if (!catalogWarningIssued) {
            REX::WARN("Loot Midgets enabled but NPC/weapon catalogs are not ready; retrying");
            catalogWarningIssued=true;
        }
    }
    auto player = RE::PlayerCharacter::GetSingleton();
    if (player && enabled) {
        if (now >= nextRegister) {
            nextRegister = now + 2s;
            registerMidgets();
        }
    }
    for (auto it = pendingDeaths.begin(); it != pendingDeaths.end();) {
        if (now >= it->second.expires) {
            REX::WARN("Loot Midget {:08X}: kill cell did not reattach in time",it->first);
            it = pendingDeaths.erase(it);
            continue;
        }
        if (now < it->second.due) {
            ++it;
            continue;
        }
        auto site = it->second.site;
        auto cell = RE::TESForm::GetFormByID<RE::TESObjectCELL>(site.cell);
        if (!cell || !cell->IsAttached()) {
            ++it;
            continue;
        }
        const auto key = it->first;
        it = pendingDeaths.erase(it);
        if (!processedDeaths.insert(key).second) continue;
        spatialCue(0x1CF633, site.origin, site.actor); // FXExplosionLunchboxFanfare, once per death
        dropMidgetPack(site);
    }
}
inline void tickVoicePitch() {
    if (!session || !enabled || midgetHandles.empty()) return;

    for (auto it = midgetHandles.begin(); it != midgetHandles.end();) {
        const auto formID = it->first;
        auto ref = it->second.get();
        auto actor = ref ? ref->As<RE::Actor>() : nullptr;
        if (actor && actor->GetFormID() == formID && !actor->IsDeleted() && !actor->IsDisabled()) {
            if (actor->IsDead(false)) queueDeath(*actor);
            else if (auto label = labels.find(formID); label != labels.end() && !namedMidget(*actor))
                publishName(*actor,label->second);
        }
        if (!actor || actor->GetFormID() != formID || actor->IsDeleted() || actor->IsDisabled() ||
            actor->IsDead(false) || (!labels.contains(formID) && !namedMidget(*actor))) {
            labels.erase(formID);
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
    if (!session) return;
    const auto now = Clock::now();
    std::erase_if(launchAudio,[now](const auto& e){return now >= e.second;});
    emitReward(now);
    tickBlessings();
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
        // Give the legendary quest time to attach the effect before launch.
        if (!blessings.empty() && blessings.front().handle.get_handle() == it->handle.get_handle() &&
            now + 1300ms < it->expires) {
            ++it;
            continue;
        }
        --budget;
        auto result = deathdrop::nativeLaunch(*ref, it->x, it->y, force, spin, true);
        if (result == deathdrop::LaunchResult::retry) {
            it->due = now + 50ms;
            ++it;
            continue;
        }
        spatialCue(0x7FBB2, ref->GetPosition(), ref->GetFormID()); // ITMBottlecapsUpx
        nextReward = now + 210ms;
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
        auto cell = event.actorDying->GetParentCell();
        if (!cell) return RE::BSEventNotifyControl::kContinue;
        const DeathSite site{event.actorDying->GetFormID(),cell->GetFormID(),event.actorDying->GetPosition()};
        auto handle = event.actorDying->GetHandle();
        if (!handle) return RE::BSEventNotifyControl::kContinue;
        const auto e = epoch.load();
        if (auto tasks = F4SE::GetTaskInterface()) {
            tasks->AddTask([handle, e, site]() mutable {
                if (!session || epoch.load() != e) return;
                auto ref = handle.get();
                auto actor = ref ? ref->As<RE::Actor>() : nullptr;
                const auto known = midgetHandles.find(site.actor);
                if ((known != midgetHandles.end() && known->second.get_handle() == handle.get_handle()) ||
                    (actor && actor->GetFormID() == site.actor && namedMidget(*actor))) queueSite(site);
            });
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};
inline DeathSink deathSink;
inline void registerSink() {
    const auto now=Clock::now();
    if (nextSinkRetry.time_since_epoch().count() && now<nextSinkRetry) return;
    nextSinkRetry=now+250ms;
    if (!deathRegistered) if (auto source=RE::TESDeathEvent::GetEventSource()) {
        source->RegisterSink(&deathSink); deathRegistered=true;
        REX::INFO("Loot Midget death listener registered");
    }
    registerContainerSinks();
}
}  // namespace lootmidget
