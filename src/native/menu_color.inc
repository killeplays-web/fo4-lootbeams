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
inline Time::time_point next{};
inline std::array<Time::time_point,count> nextWarm{};
inline std::atomic_bool debug{};
inline std::array<std::atomic_uint,count> lookupHitLogs{}, lookupMissLogs{};
inline std::array<std::atomic_uint,count> stackDiagnosticLogs{}, collisionDiagnosticLogs{};
inline void request(Page page) {
    requests.fetch_or(1u << static_cast<unsigned>(page), std::memory_order_relaxed);
}
inline void reset() {
    std::lock_guard guard(mutex);
    cache = {};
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
    cache[quick].entries.clear();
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
        if (!kind || !kind[0] || kind[1] || kind[0] < '0' || kind[0] > '5' || !name || !*name) return;
        const auto page = static_cast<unsigned>(kind[0] - '0');
        request(static_cast<Page>(page));
        int value = unchanged;
        {
            std::lock_guard guard(mutex);
            value = cache[page].lookup(name);
        }
        *p.retVal = value;
        if (debug.load(std::memory_order_relaxed)) {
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
    static Lookup lookup;
    static QueueMidgetTest queueTest;
    Scaleform::GFx::Value fn, testFn;
    movie->CreateFunction(&fn, &lookup);
    movie->CreateFunction(&testFn, &queueTest);
    const bool colorReady = plugin->SetMember("WeaponColor", fn);
    const bool testReady = plugin->SetMember("QueueMidgetTest", testFn);
    return colorReady && testReady;
}
inline int color(const std::optional<Rating>& rating) {
    return resolveColor(rating, [](unsigned tier) {
        return visual::rarityColor(tier);
    });
}
inline int color(RE::TESBoundObject* object, const RE::ExtraDataList* extra) {
    // Keep beam and menu classification/palette behavior identical.
    return color(classify(object, extra));
}
inline void collect(RE::TESObjectREFR& owner, Index& index, Page page) {
    auto list = owner.inventoryList;
    if (!list) return;
    struct Row {
        RE::BGSInventoryItem item;
        RE::BSTSmartPointer<RE::ExtraDataList> extra;
    };
    std::vector<Row> rows;
    {
        RE::BSAutoReadLock guard(list->rwLock);
        for (auto& item : list->data) {
            if (!item.object) continue;
            for (auto s = item.stackData.get(); s; s = s->nextStack.get()) {
                if (s->GetCount() > 0) rows.push_back({item,s->extra});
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
        const auto rating = classify(row.item.object, extra);
        const int tint = color(rating);
        const auto added = index.add(name, tint);

        if (debug.load(std::memory_order_relaxed)) {
            const auto weapon = row.item.object->As<RE::TESObjectWEAP>();
            const auto instance = weapon && extra ? extra->GetByType<RE::ExtraInstanceData>() : nullptr;
            const bool validInstance = instance && instance->base == weapon && instance->data;
            const int tier = rating ? static_cast<int>(rating->tier) : -1;
            const auto pageIndex = static_cast<unsigned>(page);
            if (weapon && pageIndex < count) {
                const auto seen = stackDiagnosticLogs[pageIndex].fetch_add(1, std::memory_order_relaxed);
                if (seen < 80) {
                    REX::INFO("Menu weapon page {} form {:08X} [{}]: extra={} instance={} validInstance={} tier={} rgb=#{:06X}",
                              pageIndex, row.item.object->GetFormID(), name,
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
inline void tick(RE::UI& ui, RE::PlayerCharacter& player, Time::time_point now) {
    if (!enabled) return;

    // Warm active menu pages before Scaleform first requests a row color. The
    // callback also queues a scan on demand; these timers keep changed stacks
    // and containers fresh while their menus remain open.
    if (ui.menuMode > 0 && now >= nextWarm[pip]) {
        request(pip);
        nextWarm[pip] = now + 1500ms;
    }
    if (auto menu = ui.GetMenu<RE::ContainerMenu>(); menu && menu->OnStack() && now >= nextWarm[container]) {
        request(container);
        nextWarm[container] = now + 750ms;
    }
    if (auto menu = ui.GetMenu<RE::BarterMenu>(); menu && menu->OnStack() && now >= nextWarm[barter]) {
        request(barter);
        nextWarm[barter] = now + 750ms;
    }
    if (auto menu = ui.GetMenu<RE::ExamineMenu>(); menu && menu->OnStack()) {
        if (now >= nextWarm[examine]) {
            request(examine);
            nextWarm[examine] = now + 750ms;
        }
        if (now >= nextWarm[workbench]) {
            request(workbench);
            nextWarm[workbench] = now + 750ms;
        }
    }
    if (hud.get_handle() && now >= nextWarm[quick]) {
        request(quick);
        nextWarm[quick] = now + 750ms;
    }

    if (now < next || !requests.load(std::memory_order_relaxed)) return;
    const unsigned pages = requests.exchange(0, std::memory_order_relaxed);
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
            if (auto menu = ui.GetMenu<RE::ExamineMenu>(); menu && menu->OnStack()) {
                auto obj = menu->GetCurrentObj();
                if (obj) {
                    if (auto label = menu->GetCurrentName(); label && *label) {
                        std::string name(label);
                        result.add(name, color(obj,menu->GetItemExtraDataList()));
                    }
                }
            }
        } else if (i == workbench) {
            if (auto menu = ui.GetMenu<RE::ExamineMenu>(); menu && menu->OnStack()) {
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
            auto both = [&](RE::ObjectRefHandle handle) {
                collect(player,result,static_cast<Page>(i));
                if (auto other = handle.get(); other && !other->IsDeleted() && other.get() != &player)
                    collect(*other,result,static_cast<Page>(i));
            };
            if (i == container) {
                if (auto menu = ui.GetMenu<RE::ContainerMenu>(); menu && menu->OnStack())
                    both(menu->containerRef);
            } else if (auto menu = ui.GetMenu<RE::BarterMenu>(); menu && menu->OnStack()) {
                both(menu->vendorChestRef ? menu->vendorChestRef : menu->containerRef);
            }
        }
        std::lock_guard guard(mutex);
        if (i == quick && revision != hudRevision) continue;
        if (debug.load(std::memory_order_relaxed))
            REX::INFO("Weapon name colors: page {} indexed {} labels",i,result.entries.size());
        cache[i] = std::move(result);
    }
}
} // namespace weaponui
