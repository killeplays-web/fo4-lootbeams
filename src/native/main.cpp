// SPDX-License-Identifier: GPL-3.0-or-later
#include <RE/Fallout.h>
#include <RE/B/BarterMenu.h>
#include <RE/B/BGSSoundOutput.h>
#include <RE/B/BGSSoundDescriptorForm.h>
#include <deque>
#include <RE/C/ContainerMenu.h>
#include <RE/H/HUDMenu.h>
#include <RE/E/ExamineMenu.h>
#include <RE/B/BSInputEnableLayer.h>
#include <RE/B/BSInputEnableManager.h>
#include <RE/C/ControlMap.h>
#include <RE/P/PlayerControls.h>
#include <Scaleform/G/GFx_FunctionHandler.h>
#include <Scaleform/G/GFx_Movie.h>
#include <Scaleform/G/GFx_Value.h>
#include "lootbeams/menu_color.hpp"
#include "lootbeams/legendary_api.hpp"
#include <RE/B/bhkPickData.h>
#include <RE/C/COL_LAYER.h>
#include "lootbeams/encounter.hpp"
#include <RE/M/MiddleHighProcessData.h>
#include <RE/P/ProcessLists.h>
#include <RE/S/SIT_SLEEP_STATE.h>
#include <RE/N/NEW_REFR_DATA.h>
#include <RE/P/PowerArmor.h>
#include <RE/R/REFR_LOCK.h>
#include <RE/Q/QuickContainerMode.h>
#include <RE/Q/QuickContainerStateEvent.h>
#include <F4SE/F4SE.h>
#include "lootbeams/calibration.hpp"
#include "lootbeams/loot.hpp"
#include "lootbeams/items.hpp"
#include <unordered_map>
#include <RE/A/AlchemyItem.h>
#include <RE/B/BGSNote.h>
#include <RE/T/TESObjectBOOK.h>
#include <RE/T/TESLevItem.h>
#include <RE/L/LEVELED_OBJECT.h>
#include "lootbeams/loot_midget.hpp"
namespace { bool legendary(const RE::ExtraDataList*); }
#include "death_drop.hpp"
#include "visual.hpp"
#include <atomic>
#include <chrono>
#include <thread>
#include <sstream>
#include <unordered_set>

namespace {
namespace lootmidget { inline void queueTest(); }
using namespace lootbeams;
using namespace std::chrono_literals;
std::atomic_uint64_t generation{0};
std::atomic_bool active{false}, queued{false}, started{false};
Calibration calibration;
std::unordered_set<Key> reported;

constexpr auto runtime = REL::Version{1, 11, 240, 0};
struct Snapshot {
    RE::ObjectRefHandle handle;
    Priority rank;
    Rating rating;
    float distance;
    RE::TESFormID form;
    std::chrono::steady_clock::time_point dropped;
};
std::vector<Snapshot> snapshot; // main-thread only, no owning scene pointers
using Data = RE::TESObjectWEAP::InstanceData;
Category category(RE::TESObjectWEAP& w, const Data& d) {
    auto has = [&](const char* s) {
        // Instance keyword data takes precedence when present.
        return d.keywords ? d.keywords->HasKeywordString(s) : w.HasKeywordString(s);
    };
    if (w.IsThrownWeapon()) {
        return Category::thrown;
    }
    if (w.IsMeleeWeapon() || has("WeaponTypeUnarmed")) {
        return Category::melee;
    }
    for (auto s : {"WeaponTypeFatman", "WeaponTypeMissileLauncher", "WeaponTypeBroadsider",
                   "WeaponTypeFlamer", "WeaponTypeGatlingLaser", "WeaponTypeMinigun", "WeaponTypeJunkJet"}) {
        if (has(s)) {
            return Category::heavy;
        }
    }
    if (has("WeaponTypeShotgun")) {
        return Category::shotgun;
    }
    if (has("WeaponTypeRifle")) {
        return Category::rifle;
    }
    if (has("WeaponTypePistol")) {
        return Category::pistol;
    }
    return Category::other;
}
Stats stats(const Data& d) {
    float damage = d.attackDamage;
    if (d.damageTypes) {
        for (auto& entry : *d.damageTypes) {
            damage += static_cast<float>(entry.second.i);
        }
    }
    const bool gun = d.type.get() == RE::WEAPON_TYPE::kGun;
    return {damage,
            float(d.value),
            gun ? std::optional<float>(d.ammoCapacity) : std::nullopt,
            gun ? std::optional<float>(d.maxRange) : std::nullopt,
            gun ? std::optional<float>(static_cast<float>(std::max(0, int(d.accuracyBonus)))) : std::nullopt,
            d.speed > 0 ? std::optional<float>(d.speed) : std::nullopt};
}
// Effects listed in the game's legendary rules; filled by Loot Midgets.
std::unordered_set<std::uint32_t> ruleLegendaryMods;
bool legendary(const RE::ExtraDataList* extra) {
    if (!extra) {
        return false;
    }
    auto mods = extra->GetByType<RE::BGSObjectInstanceExtra>();
    if (!mods || !mods->values) {
        return false;
    }
    for (auto& entry : mods->GetIndexData()) {
        if (entry.disabled) {
            continue;
        }
        auto mod = RE::TESForm::GetFormByID<RE::BGSMod::Attachment::Mod>(entry.objectID);
        if (!mod) {
            continue;
        }
        if (ruleLegendaryMods.contains(entry.objectID)) {
            return true;
        }
        auto slot = RE::BGSKeyword::GetTypedKeywordByIndex(RE::KeywordType::kAttachPoint,
                                                           mod->attachPoint.keywordIndex);
        if (slot && slot->formEditorID == "ap_Legendary") {
            return true;
        }
    }
    return false;
}
void calibrate() {
    calibration = Calibration{};
    unsigned count = 0;
    if (auto data = RE::TESDataHandler::GetSingleton()) {
        for (auto w : data->GetFormArray<RE::TESObjectWEAP>()) {
            if (!w || w->IsBoundWeapon() || w->IsEmbeddedWeapon()) {
                continue;
            }
            calibration.add(category(*w, w->weaponData), stats(w->weaponData));
            ++count;
        }
    }
    calibration.finish();
    REX::INFO("Calibrated {} weapon base forms", count);
}
#include "loot_options.inc"
#include "menu_color.inc"
#include "loot_midget.hpp"
void scan(std::chrono::steady_clock::time_point now);
#include "tracking.inc"

void scan(Clock::time_point now) {
    Ranking ranking(snapshot);
    auto player = RE::PlayerCharacter::GetSingleton();
    auto here = player ? player->GetParentCell() : nullptr;
    if (!here) {
        return;
    }
    const auto at = player->GetPosition();
    unsigned count = 0;
    for (auto it = tracked.begin(); it != tracked.end();) {
        auto [form, handle] = *it;
        auto ref = handle.get();
        if (!ref || ref->GetFormID() != form || ref->IsDeleted() || ref->IsDisabled()) {
            it = tracked.erase(it);
            continue;
        }
        ++it;
        auto cell = ref->GetParentCell();
        if (!cell || !cell->IsAttached() ||
            (cell != here &&
             (cell->IsInterior() || here->IsInterior() || cell->worldSpace != here->worldSpace))) {
            continue;
        }
        auto root = ref->Get3D();
        if (!root) {
            continue;
        }
        auto p = visual::center(*root, *ref);
        float dist = length({p.x - at.x, p.y - at.y, p.z - at.z});
        if (!std::isfinite(dist) || dist >= visual::range) {
            continue;
        }
        auto obj = ref->GetObjectReference();
        auto rating = classify(obj, ref->extraList.get());
        if (!rating || !loot::allowed(rating->tier, visual::minTier, options.onlyLegendary)) {
            continue;
        }
        Key key = handle.get_handle();
        auto event = fresh.find(key);
        auto dropped = event == fresh.end() ? now - 10s : event->second;
        if (legendaryTier(rating->tier) && options.sound && !lootmidget::launchAudio.contains(key) && event != fresh.end() &&
            now - dropped < 1s && sounded.insert(key).second) {
            soundDrop(obj, p);
        }
        auto rank = priority({key, rating->tier, dist}, visual::range, false);
        ranking.add(Snapshot{handle, rank, *rating, dist, form, dropped});
        ++count;
    }
    ranking.finish();
    if (!visual::debugLog) {
        return;
    }
    std::unordered_set<Key> selected;
    for (auto& s : snapshot) {
        selected.insert(s.rank.key);
        if (!reported.contains(s.rank.key)) {
            REX::INFO("Loot handle {:08X}: tier {}, score {:.2f}, evidence {:.2f}, distance {:.0f}",
                      s.rank.key, static_cast<unsigned>(s.rating.tier), s.rating.score, s.rating.coverage,
                      s.distance);
        }
    }
    reported.swap(selected);
    static Clock::time_point lastLog{};
    if (now - lastLog > 10s) {
        lastLog = now;
        REX::INFO("Scan: {} tracked, {} eligible, {} selected", tracked.size(), count, snapshot.size());
    }
}
settings::Values currentSettings;
void applySettings(settings::Values values) {
    currentSettings = std::move(values);
    visual::loadConfig(currentSettings);
    options.load(currentSettings);
    weaponui::enabled = settings::number(currentSettings, "main:bWeaponNameColors", 1, 0, 1) != 0;
    weaponui::debug = settings::number(currentSettings, "main:bDebugLog", 0, 0, 1) != 0;
    weaponui::reset();
    lootmidget::loadConfig(currentSettings);

    nextSelection = {};
    nextWorld = {};
}
void loop() {
    for (;;) {
        std::this_thread::sleep_for(16ms);
        if (!active.load() || queued.exchange(true)) {
            continue;
        }
        auto tasks = F4SE::GetTaskInterface();
        if (!tasks) {
            queued = false;
            continue;
        }
        tasks->AddTask([epoch = generation.load()] {
            struct Reset {
                ~Reset() { queued = false; }
            } reset;
            if (!active.load() || generation.load() != epoch) {
                return;
            }

            static auto last = Clock::now(), lastDrop = last - 1s, lastConfig = last - 2s;
            auto now = Clock::now();
            float dt = std::clamp(std::chrono::duration<float>(now - last).count(), 0.f, .1f);
            last = now;
            auto ui = RE::UI::GetSingleton();
            auto player = RE::PlayerCharacter::GetSingleton();
            if (!ui || !player || !player->GetParentCell() ||
                ui->GetMenuOpen(RE::BSFixedString("LoadingMenu"))) {
                lootmidget::burst::clear();
                lootmidget::clearPlans();
                visual::clear();
                visual::weaponAnchors.clear();
                resetTracking();
                return;
            }
            weaponui::tick(*ui, *player, now);
            lootmidget::tickVoicePitch();
            if (ui->menuMode > 0) {
                visual::lateSession.store(false, std::memory_order_release);
                nextSelection = {};
                lastConfig = now - 2s;
                return;
            }
            if (now - lastConfig >= 1s) {
                lastConfig = now;
                auto values = settings::read();
                if (values != currentSettings) {
                    applySettings(std::move(values));
                    deathdrop::loadConfig(currentSettings);
                }
            }
            lootmidget::frame(*player, dt);
            if (now - lastDrop >= 250ms) {
                deathdrop::tick();
                lootmidget::tick();
                lastDrop = now;
            }
            deathdrop::tickLaunches();
            lootmidget::tickLaunches();
            auto currentCell = player->GetParentCell()->GetFormID();
            if (currentCell != cellID) {
                visual::lateSession.store(false);
                nextWorld = {};
                cellID = currentCell;
            }
            static bool displaying = false;
            if (!visual::enabled) {
                deathdrop::droppedHandles.clear();
                if (displaying) {
                    visual::clear();
                    visual::weaponAnchors.clear();
                    resetTracking();
                    displaying = false;
                }
                return;
            }
            displaying = true;
            refresh(now);
            static bool idle = false;
            if (!idle || !snapshot.empty()) {
                visual::tick(snapshot, dt);
            }
            idle = snapshot.empty();
            if (visual::debugLog) {
                static Clock::time_point window = now;
                static double total = 0, peak = 0;
                static unsigned tasksRun = 0;
                double ms = std::chrono::duration<double, std::milli>(Clock::now() - now).count();
                peak = std::max(peak, ms);
                total += ms;
                ++tasksRun;
                if (now - window >= 10s) {
                    REX::INFO("Task time ms: avg {:.3f}, max {:.3f}, samples {}, tracked {}, selected {}",
                              total / tasksRun, peak, tasksRun, tracked.size(), snapshot.size());
                    total = peak = 0;
                    tasksRun = 0;
                    window = now;
                }
            }
        });
    }
}
void message(F4SE::MessagingInterface::Message* m) {
    switch (m->type) {
    case F4SE::MessagingInterface::kGameDataReady:
        calibrate();
        events.start();
        deathdrop::registerSink();
        lootmidget::registerSink();
        visual::initLights();
        if (!started.exchange(true)) {
            std::thread(loop).detach();
        }
        break;
    case F4SE::MessagingInterface::kPreLoadGame:
        active = false;
        ++generation;
        visual::clear();
        visual::weaponAnchors.clear();
        deathdrop::clear();
        lootmidget::clear();
        weaponui::reset();
        resetTracking();
        break;
    case F4SE::MessagingInterface::kPostLoadGame:
    case F4SE::MessagingInterface::kNewGame:
        active = false;
        ++generation;
        visual::clear();
        visual::sweepSavedArts();
        visual::weaponAnchors.clear();
        applySettings(settings::read());
        resetTracking();
        deathdrop::begin(currentSettings);
        lootmidget::begin(currentSettings);
        ruleLegendaryMods.clear();
        lootmidget::refreshLegendaryMods();
        active = true;
        break;
    default:
        break;
    }
}
} // namespace
F4SE_PLUGIN_LOAD(const F4SE::LoadInterface* f4se) {
    if (f4se->RuntimeVersion() != runtime) {
        return false;
    }
    F4SE::Init(f4se);
    auto messaging = F4SE::GetMessagingInterface();
    if (!messaging || !F4SE::GetTaskInterface()) {
        return false;
    }
    if (!messaging->RegisterListener(message)) {
        return false;
    }
    if (auto sf = F4SE::GetScaleformInterface(); !sf || !sf->Register("LootBeams", weaponui::install))
        REX::WARN("Weapon name color callback unavailable");
    lootmidget::registerSerialization();
    if (settings::number(settings::read(), "main:bLatePlacedSync", 1, 0, 1)) {
        visual::installLatePlacedHook();
    } else {
        REX::INFO("Render follow hook skipped at startup");
    }
    REX::INFO("LootBeams 1.0.1 native runtime initialized");
    return true;
}

