// The optional Test 4 renderers ask for a color only. No GFx values leave
// the movie thread and no game references are resolved in the callback.
namespace weaponui {
using namespace lootbeams::menucolor;
using Time = std::chrono::steady_clock;
enum Page : unsigned { pip, container, barter, quick, examine, workbench, count };
inline std::array<Index,count> cache;
inline std::mutex mutex;
inline std::atomic_uint requests{};
inline std::atomic_bool enabled{};
inline RE::ObjectRefHandle hud;
inline unsigned hudRevision{};
inline std::atomic_bool urgent{};
inline unsigned displayRevision{};
using Owners = std::array<unsigned,3>;
inline std::array<Owners,count> owners{};
inline std::array<bool,count> dirty{};
inline Time::time_point next{};
inline std::array<Time::time_point,count> nextWarm{};
inline std::atomic_bool debug{};
inline std::array<std::atomic_uint,count> lookupHitLogs{}, lookupMissLogs{};
inline std::array<std::atomic_uint,count> stackDiagnosticLogs{}, collisionDiagnosticLogs{};
inline void request(Page page) {
    requests.fetch_or(1u << static_cast<unsigned>(page), std::memory_order_relaxed);
}
inline unsigned trailingStars(std::string_view label) {
    constexpr std::string_view star = "\xE2\x98\x85";
    auto space = [](char c) { return c == ' ' || c == '\\t' || c == '\\r' || c == '\\n'; };
    while (!label.empty() && space(label.back())) label.remove_suffix(1);
    unsigned count = 0;
    while (label.ends_with(star)) {
        ++count;
        label.remove_suffix(star.size());
        while (!label.empty() && space(label.back())) label.remove_suffix(1);
    }
    return count;
}
inline void addLegendary(Index& index, std::string_view label,
                         RE::TESBoundObject* object, const RE::ExtraDataList* extra, int tint) {
    if (!object || !extra) return;
    const auto* api = legendaryapi::get();
    auto instance = extra->GetByType<RE::BGSObjectInstanceExtra>();
    auto vanilla = const_cast<RE::ExtraDataList*>(extra)->GetLegendaryMod();
    int stars = 0;
    if (api) {
        if (instance && api->itemStarsOf) stars = api->itemStarsOf(object, extra, instance);
        else if (api->itemStars) stars = api->itemStars(object, extra);
    }
    if (stars <= 0 && vanilla) stars = 1;
    index.addItemStars(label, std::clamp(stars, 0, 5));
    if (stars > 0 && stars <= 5) index.addRanked(label, stars, tint);
    bool foundEffect = false;
    if (instance && instance->values && api && api->starSlot) {
        for (const auto& entry : instance->GetIndexData()) {
            if (entry.disabled) continue;
            auto mod = RE::TESForm::GetFormByID<RE::BGSMod::Attachment::Mod>(entry.objectID);
            if (!mod) continue;
            const int reported = api->starSlot(mod);
            const int slot = std::clamp(reported > 0 ? reported : (mod == vanilla ? 1 : 0), 0, 5);
            if (const auto name = mod->GetFullName(); name && *name) {
                // Record zero-star mods too. The inspect cache uses membership
                // to distinguish "this item's effect has no stars" from "not
                // this item's effect; try the workbench cache". A vanilla
                // legendary OMOD is promoted to one star when B21 does not
                // recognize its slot.
                index.addEffectStars(name, slot);
                foundEffect |= slot > 0;
            }
        }
    }
    if (!foundEffect && vanilla) {
        if (const auto name = vanilla->GetFullName(); name && *name)
            index.addEffectStars(name, 1);
    }
}
#include "workbench_trace.inc"
inline void reset() {
    benchtrace::trace = {};
    std::lock_guard guard(mutex);
    cache = {};
    owners = {};
    dirty = {};
    ++displayRevision;
    requests = 1u << pip;  // Build the player's index before the Pip-Boy asks.
    hud = {};
    ++hudRevision;
    next = {};
    nextWarm = {};
}
inline void target(RE::ObjectRefHandle owner) {
    std::lock_guard guard(mutex);
    if (owner.get_handle() == hud.get_handle()) return;
    hud = owner;
    ++hudRevision;
    cache[quick].clear();
    ++displayRevision;
    urgent = true;
    if (owner.get_handle()) request(quick);  // QuickLoot state arrives before its rows render.
}
class Lookup final : public Scaleform::GFx::FunctionHandler {
public:
    void Call(const Params& p) override {
        if (!p.retVal) return;
        *p.retVal = unchanged;
        if (!enabled || !active || p.argCount != 2 || !p.args ||
            !p.args[0].IsString() || !p.args[1].IsString()) return;
        const auto kind = p.args[0].GetString();
        const auto name = p.args[1].GetString();
        if (!kind || !kind[0] || kind[1] || !name || !*name) return;
        int value = unchanged;
        unsigned page = examine;
        if (kind[0] == 'x') {
            request(examine);
            request(workbench);
            std::lock_guard guard(mutex);
            value = cache[examine].contains(name) ? cache[examine].lookup(name)
                                                    : cache[workbench].lookup(name);
        } else {
            if (kind[0] < '0' || kind[0] > '5') return;
            page = static_cast<unsigned>(kind[0] - '0');
            request(static_cast<Page>(page));
            std::lock_guard guard(mutex);
            value = cache[page].lookup(name);
            // A move can bind a new destination row before either index
            // has been rebuilt. Refresh both sides on the next scan even
            // when just one renderer requested a color.
            if (page == container || page == barter) request(pip);
        }
        *p.retVal = value;
        if (debug.load(std::memory_order_relaxed) && kind[0] != 'x') {
            if (value == unchanged) {
                const auto seen = lookupMissLogs[page].fetch_add(1, std::memory_order_relaxed);
                if (seen < 16) REX::INFO("WeaponColor miss: page {} name [{}]", page, name);
            } else {
                const auto seen = lookupHitLogs[page].fetch_add(1, std::memory_order_relaxed);
                if (seen < 80) REX::INFO("WeaponColor hit: page {} name [{}] -> #{:06X}", page, name, value);
            }
        }
    }
};
class LookupStars final : public Scaleform::GFx::FunctionHandler {
public:
    void Call(const Params& p) override {
        if (!p.retVal) return;
        *p.retVal = 0;
        if (!enabled || !active || p.argCount != 3 || !p.args ||
            !p.args[0].IsString() || !p.args[1].IsString() || !p.args[2].IsString()) return;
        const auto pageText = p.args[0].GetString();
        const auto name = p.args[1].GetString();
        const auto kind = p.args[2].GetString();
        if (!pageText || !pageText[0] || pageText[1] || !name || !*name ||
            !kind || kind[1] || (kind[0] != 'i' && kind[0] != 'e')) return;
        const bool effect = kind[0] == 'e';
        int stars = 0;
        if (pageText[0] == 'x') {
            request(examine);
            request(workbench);
            std::lock_guard guard(mutex);
            const auto& first = cache[examine];
            const auto& second = cache[workbench];
            stars = first.containsStars(name, effect) ? first.lookupStars(name, effect)
                                                        : second.lookupStars(name, effect);
        } else {
            if (pageText[0] < '0' || pageText[0] > '5') return;
            const auto page = static_cast<unsigned>(pageText[0] - '0');
            request(static_cast<Page>(page));
            std::lock_guard guard(mutex);
            stars = cache[page].lookupStars(name, effect);
        }
        const int existing = static_cast<int>(trailingStars(name));
        const int result = stars > 0
            ? (existing > 0 ? -std::min(stars, 5) : std::min(stars, 5))
            : (existing > 0 ? -std::min(existing, 5) : 0);
        *p.retVal = result;
    }
};
class Revision final : public Scaleform::GFx::FunctionHandler {
public:
    void Call(const Params& p) override {
        if (!p.retVal) return;
        std::lock_guard guard(mutex);
        *p.retVal = int(displayRevision & 0x7fffffffu);
    }
};
class QueueMidgetTest final : public Scaleform::GFx::FunctionHandler {
public:
    void Call(const Params& p) override {
        if (!p.retVal) return;
        *p.retVal = false;
        if (p.argCount != 0) return;
        if (auto tasks = F4SE::GetTaskInterface()) {
            tasks->AddTask([] { lootmidget::queueTest(); });
            *p.retVal = true;
        }
    }
};
inline bool F4SEAPI install(Scaleform::GFx::Movie* movie, Scaleform::GFx::Value* plugin) {
    if (!movie || !plugin) return false;
    static Revision revision;
    Scaleform::GFx::Value revisionFn;
    movie->CreateFunction(&revisionFn, &revision);
    plugin->SetMember("WeaponColorRevision",revisionFn);
    static Lookup lookup;
    static LookupStars lookupStars;
    static QueueMidgetTest queueTest;
    Scaleform::GFx::Value fn, starsFn, testFn;
    movie->CreateFunction(&fn, &lookup);
    movie->CreateFunction(&starsFn, &lookupStars);
    movie->CreateFunction(&testFn, &queueTest);
    const bool colorReady = plugin->SetMember("WeaponColor", fn);
    const bool starsReady = plugin->SetMember("WeaponStars", starsFn);
    const bool testReady = plugin->SetMember("QueueMidgetTest", testFn);
    return colorReady && starsReady && testReady;
}
inline int color(const std::optional<Rating>& rating) {
    if (rating && rating->tier == Tier::common) return 0xffffff;
    return resolveColor(rating, [](unsigned tier) {
        return visual::rarityColor(tier);
    });
}
inline std::optional<Rating> menuRating(RE::TESBoundObject* object, const RE::ExtraDataList* extra,
                                         const RE::TBO_InstanceData* instance = nullptr) {
    // Clothing is ARMO, including mod outfits with no protection. The world
    // armor beam switch defaults to off and should not disable row colors.
    if (!object || options.blocked.contains(object->GetFormID())) return {};
    if (auto armor = object->As<RE::TESObjectARMO>())
        return armorRating(*armor, extra, instance);
    return classify(object, extra, instance);
}
inline int color(RE::TESBoundObject* object, const RE::ExtraDataList* extra) {
    if (object && object->As<RE::TESAmmo>() && !options.blocked.contains(object->GetFormID())) return 0xffffff;
    return color(menuRating(object, extra));
}
inline void collect(RE::TESObjectREFR& owner, Index& index, Page page) {
    auto list = owner.inventoryList;
    if (!list) return;
    struct Row {
        RE::BGSInventoryItem item;
        RE::BSTSmartPointer<RE::ExtraDataList> extra;
        RE::BSTSmartPointer<RE::TBO_InstanceData> instance;
    };
    std::vector<Row> rows;
    {
        RE::BSAutoReadLock guard(list->rwLock);
        for (auto& item : list->data) {
            if (!item.object) continue;
            const bool equipment = item.object->IsWeapon() || item.object->As<RE::TESObjectARMO>();
            std::uint32_t slot = 0;
            for (auto s = item.stackData.get(); s; s = s->nextStack.get(), ++slot) {
                if (s->GetCount() <= 0) continue;
                Row row{item,s->extra,{}};
                // Resolve by stack, not by base form. Never retain a borrowed instance.
                if (equipment && (page == container || page == barter || page == pip || page == quick || page == workbench)) {
                    auto data = item.GetInstanceData(slot);
                    if (data && data != item.object->GetBaseInstanceData()) row.instance.reset(data);
                }
                rows.push_back(std::move(row));
            }
        }
    }
    // Resolve display names outside the list lock. Keep other item types in
    // the index as vetoes in case a player has renamed a weapon to match one.
    for (auto& row : rows) {
        auto extra = row.extra.get();
        const auto label = row.item.GetDisplayFullName(extra);
        if (!label || !*label) continue;

        std::string name(label);
        const auto rating = menuRating(row.item.object, extra, row.instance.get());
        const int tint = row.item.object->As<RE::TESAmmo>() && !options.blocked.contains(row.item.object->GetFormID()) ? 0xffffff : color(rating);
        const auto added = index.add(name, tint);
        addLegendary(index, name, row.item.object, extra, tint);

        if (debug.load(std::memory_order_relaxed)) {
            const auto weapon = row.item.object->As<RE::TESObjectWEAP>();
            const auto instance = weapon && extra ? extra->GetByType<RE::ExtraInstanceData>() : nullptr;
            const bool validInstance = instance && instance->base == weapon && instance->data;
            const int tier = rating ? static_cast<int>(rating->tier) : -1;
            const auto pageIndex = static_cast<unsigned>(page);
            if ((weapon || row.item.object->As<RE::TESObjectARMO>()) && pageIndex < count) {
                const auto seen = stackDiagnosticLogs[pageIndex].fetch_add(1, std::memory_order_relaxed);
                if (seen < 80) {
                    REX::INFO("Menu equipment page {} owner {:08X} form {:08X} [{}]: stackData={} extra={} instance={} validInstance={} tier={} rgb=#{:06X}",
                              pageIndex, owner.GetFormID(), row.item.object->GetFormID(), name, row.instance.get() != nullptr,
                              extra != nullptr, instance != nullptr, validInstance, tier,
                              tint == unchanged ? 0xFFFFFF : tint);
                }
            }
            if (added.state == AddState::conflict && pageIndex < count) {
                const auto collisions = collisionDiagnosticLogs[pageIndex].fetch_add(1, std::memory_order_relaxed);
                if (collisions < 40) {
                    REX::WARN("Menu color name collision page {} [{}] form {:08X}: previous RGB {} incoming RGB {}; lookup vetoed",
                              pageIndex, name, row.item.object->GetFormID(),
                              added.previous, tint);
                }
            }
        }
    }
}
inline Owners inventoryOwners(RE::ContainerMenu& menu) {
    auto source = menu.containerInv.inventoryRef;
    return {(source ? source : menu.containerRef).get_handle(),0,0};
}
inline Owners inventoryOwners(RE::BarterMenu& menu) {
    return {menu.vendorChestRef.get_handle(),menu.containerRef.get_handle(),menu.vendorActor.get_handle()};
}

// The first SetEntryText can precede our inventory snapshot. Post one
// repaint after both indices are published, never while holding mutex:
// UpdateEntry calls WeaponColor synchronously. Resolve all clips afresh.
template <class Menu>
void scheduleRepaint(Menu* menu, Page page) {
    if (!dirty[page] || !menu || !menu->OnStack() || menu->menuOpening || menu->suppressed) return;
    if constexpr (std::is_same_v<Menu,RE::BarterMenu>) {
        if (menu->confirmingTrade) return;
    }
    auto tasks = F4SE::GetTaskInterface();
    if (!tasks) return;
    dirty[page] = false;
    tasks->AddUITask([page, expected = owners[page], epoch = generation.load()] {
        if (!enabled || !active || generation.load() != epoch) return;
        auto ui = RE::UI::GetSingleton();
        if (!ui) return;
        auto current = ui->GetMenu<Menu>();
        if (!current || !current->OnStack() || current->menuOpening || current->suppressed ||
            inventoryOwners(*current.get()) != expected || !current->menuObj.IsObject()) return;
        if constexpr (std::is_same_v<Menu,RE::BarterMenu>) {
            if (current->confirmingTrade) return;
        }
        Scaleform::GFx::Value panel, playerList, otherList;
        unsigned left = 0, right = 0;
        if (current->menuObj.GetMember("PlayerInventory_mc",&panel) && panel.IsObject() &&
            panel.GetMember("PlayerList_mc",&playerList)) left = refreshVisible(playerList);
        if (current->OnStack() && current->menuObj.GetMember("ContainerList_mc",&otherList))
            right = refreshVisible(otherList);
        if (debug.load(std::memory_order_relaxed))
            REX::INFO("Menu color repaint page {}: {} player, {} other",static_cast<unsigned>(page),left,right);
    });
}
#include "loot_labels.inc"
inline void tick(RE::UI& ui, RE::PlayerCharacter& player, Time::time_point now) {
    benchtrace::sample(ui, now);
    if (!enabled) {
        labels::schedule(now,{},true);
        return;
    }

    // Warm active menu pages before Scaleform first requests a row color. The
    // callback also queues a scan on demand; these timers keep changed stacks
    // and containers fresh while their menus remain open.
    if (ui.menuMode > 0 && now >= nextWarm[pip]) {
        request(pip);
        nextWarm[pip] = now + 1500ms;
    }
    // The two lists may show identically named stacks with different rolls.
    // Player rows use page 0. Pages 1 and 2 belong exclusively to the other owner.
    auto warm = [&](Page page, std::array<unsigned,3> owner) {
        const bool open = owner != std::array<unsigned,3>{};
        if (owners[page] != owner) {
            owners[page] = owner;
            dirty[page] = open;
            std::lock_guard guard(mutex);
            cache[page].clear();
            ++displayRevision;
            nextWarm[page] = {};
            urgent = true;
        }
        if (open && now >= nextWarm[page]) {
            request(page);
            request(pip);
            nextWarm[page] = now + 400ms;
        }
    };
    auto chest = ui.GetMenu<RE::ContainerMenu>();
    auto shop = ui.GetMenu<RE::BarterMenu>();
    warm(container, chest && chest->OnStack() ? inventoryOwners(*chest.get()) : Owners{});
    warm(barter, shop && shop->OnStack() ? inventoryOwners(*shop.get()) : Owners{});
    if (auto menu = ui.GetMenu<RE::ExamineMenu>(); menu && menu->OnStack() && !menu->queueHide && !menu->hiding) {
        if (now >= nextWarm[examine]) {
            request(examine);
            nextWarm[examine] = now + 750ms;
        }
        if (now >= nextWarm[workbench]) {
            request(workbench);
            nextWarm[workbench] = now + 750ms;
        }
    }
    bool hasQuickTarget;
    {
        std::lock_guard guard(mutex);
        hasQuickTarget = static_cast<bool>(hud);
    }
    if (hasQuickTarget && now >= nextWarm[quick]) {
        request(quick);
        nextWarm[quick] = now + 750ms;
    }

    if ((!urgent.exchange(false) && now < next) || !requests.load(std::memory_order_relaxed)) {
        labels::schedule(now,owners[container],false);
        return;
    }
    unsigned pages = requests.exchange(0, std::memory_order_relaxed);
    if (pages & (1u << pip)) {
        for (Page side : {container,barter})
            if (owners[side] != Owners{}) pages |= 1u << side;
    }
    next = now + 250ms;
    for (unsigned i=0; i<count; ++i) {
        if (!(pages & (1u << i))) continue;
        Index result;
        unsigned revision = 0;
        if (i == quick) {
            RE::ObjectRefHandle handle;
            {
                std::lock_guard guard(mutex);
                handle = hud;
                revision = hudRevision;
            }
            if (auto ref = handle.get(); ref && !ref->IsDeleted()) collect(*ref,result,Page::quick);
        } else if (i == examine) {
            if (auto menu = ui.GetMenu<RE::ExamineMenu>(); menu && menu->OnStack() && !menu->queueHide && !menu->hiding) {
                auto obj = menu->GetCurrentObj();
                if (obj) {
                    if (auto label = menu->GetCurrentName(); label && *label) {
                        std::string name(label);
                        auto extra = menu->GetItemExtraDataList();
                        const int tint = color(obj,extra);
                        result.add(name, tint);
                        addLegendary(result, name, obj, extra, tint);
                    }
                }
            }
        } else if (i == workbench) {
            if (auto menu = ui.GetMenu<RE::ExamineMenu>(); menu && menu->OnStack() && !menu->queueHide && !menu->hiding) {
                auto collectHandle = [&](RE::ObjectRefHandle handle) {
                    if (auto ref = handle.get(); ref && !ref->IsDeleted()) {
                        collect(*ref,result,Page::workbench);
                    }
                };
                // The crafting/workbench ExamineMenu can draw from the player's
                // inventory, the workbench, and shared workshop containers.
                collectHandle(menu->inventorySource);
                if (menu->workbenchContainerRef) collect(*menu->workbenchContainerRef,result,Page::workbench);
                if (menu->sharedContainerRef) collect(*menu->sharedContainerRef,result,Page::workbench);
                for (auto& shared : menu->sharedContainers) {
                    if (shared) collect(*shared,result,Page::workbench);
                }
            }
        } else if (i == pip) {
            collect(player,result,static_cast<Page>(i));
        } else {
            std::array<unsigned,3> seen{};
            std::size_t used = 0;
            auto otherOwner = [&](RE::ObjectRefHandle handle) {
                if (!handle || std::find(seen.begin(),seen.end(),handle.get_handle()) != seen.end()) return;
                seen[used++] = handle.get_handle();
                if (auto other = handle.get(); other && !other->IsDeleted() && other.get() != &player)
                    collect(*other,result,static_cast<Page>(i));
            };
            if (i == container && chest && chest->OnStack()) {
                const auto source = chest->containerInv.inventoryRef;
                otherOwner(source ? source : chest->containerRef);
            } else if (i == barter && shop && shop->OnStack()) {
                // A merchant's sellable stock can span chest and actor.
                // Keep same-label conflicts vetoed, never borrow the player's tint.
                otherOwner(shop->vendorChestRef);
                otherOwner(shop->containerRef);
                otherOwner(shop->vendorActor);
            }
        }
        std::lock_guard guard(mutex);
        if (i == quick && revision != hudRevision) continue;
        if (debug.load(std::memory_order_relaxed))
            REX::INFO("Weapon name colors: page {} indexed {} labels",i,result.entries.size());
        if (cache[i].entries != result.entries || cache[i].ranked != result.ranked ||
            cache[i].itemStars != result.itemStars || cache[i].effectStars != result.effectStars) {
            ++displayRevision;
            for (Page side : {container,barter}) {
                if ((i == pip || i == side) && owners[side] != Owners{}) dirty[side] = true;
            }
        }
        cache[i] = std::move(result);
    }
    scheduleRepaint(chest.get(),container);
    scheduleRepaint(shop.get(),barter);
    labels::schedule(now,owners[container],false);
}
} // namespace weaponui
