// The optional Test 4 renderers ask for a color only. No GFx values leave
// the movie thread and no game references are resolved in the callback.
namespace weaponui {
using namespace lootbeams::menucolor;
using Time = std::chrono::steady_clock;
enum Page : unsigned { pip, container, barter, quick, examine, count };
inline std::array<Index,count> cache;
inline std::mutex mutex;
inline std::atomic_uint requests{};
inline std::atomic_bool enabled{};
inline RE::ObjectRefHandle hud;
inline unsigned hudRevision{};
inline Time::time_point next{};
inline std::array<Time::time_point,count> nextWarm{};
inline std::atomic_bool debug{};
inline std::array<std::atomic_uint,count> lookupLogs{};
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
        if (!kind || !kind[0] || kind[1] || kind[0] < '0' || kind[0] > '4' || !name || !*name) return;
        const auto page = static_cast<unsigned>(kind[0] - '0');
        request(static_cast<Page>(page));
        int value = unchanged;
        {
            std::lock_guard guard(mutex);
            value = cache[page].lookup(name);
        }
        *p.retVal = value;
        if (debug.load(std::memory_order_relaxed)) {
            const auto seen = lookupLogs[page].fetch_add(1, std::memory_order_relaxed);
            if (seen < 12) REX::INFO("WeaponColor query: page {} name [{}] -> {}", page, name, value);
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
inline int color(RE::TESBoundObject* object, const RE::ExtraDataList* extra) {
    // Use the exact classifier and palette used by world-beam selection. Do
    // not narrow menu colors to weapons: supported armor, ammo, aid and
    // collectible tiers must receive their corresponding beam colors too.
    return resolveColor(classify(object, extra), [](unsigned tier) {
        return visual::rarityColor(tier);
    });
}
inline void collect(RE::TESObjectREFR& owner, Index& index) {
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
        if (label && *label) {
            std::string name(label);
            index.add(name, color(row.item.object, extra));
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
    if (auto menu = ui.GetMenu<RE::ExamineMenu>(); menu && menu->OnStack() && now >= nextWarm[examine]) {
        request(examine);
        nextWarm[examine] = now + 750ms;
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
            if (auto ref = handle.get(); ref && !ref->IsDeleted()) collect(*ref,result);
        } else if (i == examine) {
            if (auto menu = ui.GetMenu<RE::ExamineMenu>(); menu && menu->OnStack()) {
                auto obj = menu->GetCurrentObj();
                if (obj && obj->As<RE::TESObjectWEAP>()) {
                    if (auto label = menu->GetCurrentName(); label && *label) {
                        std::string name(label);
                        result.add(name, color(obj,menu->GetItemExtraDataList()));
                    }
                }
            }
        } else if (i == pip) {
            collect(player,result);
        } else {
            auto both = [&](RE::ObjectRefHandle handle) {
                collect(player,result);
                if (auto other = handle.get(); other && !other->IsDeleted() && other.get() != &player)
                    collect(*other,result);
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
