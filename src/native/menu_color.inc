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
inline bool debug{};
inline void reset() {
    std::lock_guard guard(mutex);
    cache = {};
    requests = 0;
    hud = {};
    ++hudRevision;
    next = {};
}
inline void target(RE::ObjectRefHandle owner) {
    std::lock_guard guard(mutex);
    if (owner.get_handle() == hud.get_handle()) return;
    hud = owner;
    ++hudRevision;
    cache[quick].entries.clear();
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
        const auto page = static_cast<unsigned>(kind[0] - '0');
        if (page >= count) return;
        requests.fetch_or(1u << page);
        std::lock_guard guard(mutex);
        *p.retVal = cache[page].lookup(name);
    }
};
inline bool F4SEAPI install(Scaleform::GFx::Movie* movie, Scaleform::GFx::Value* plugin) {
    if (!movie || !plugin) return false;
    static Lookup lookup;
    Scaleform::GFx::Value fn;
    movie->CreateFunction(&fn, &lookup);
    return plugin->SetMember("WeaponColor", fn);
}
inline int color(RE::TESBoundObject* object, const RE::ExtraDataList* extra) {
    if (object && object->As<RE::TESObjectWEAP>()) {
        if (auto rating = classify(object, extra))
            return rgb(visual::rarityColor(static_cast<unsigned>(rating->tier)));
    }
    return unchanged;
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
    if (!enabled || now < next || !requests.load()) return;
    const unsigned pages = requests.exchange(0);
    next = now + 350ms;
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
                if (auto other = handle.get(); other && !other->IsDeleted()) {
                    collect(player,result);
                    if (other.get() != &player) collect(*other,result);
                }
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
        if (debug && result.entries.size() != cache[i].entries.size())
            REX::INFO("Weapon name colors: page {} indexed {} labels",i,result.entries.size());
        cache[i] = std::move(result);
    }
}
} // namespace weaponui
