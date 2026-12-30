// Runs in weaponui. These HUD renderers may have no WeaponColor callback.
// Only touch live name fields from a UI task, after the row has bound its data.
namespace labels {
using Value = Scaleform::GFx::Value;
using RGB = std::array<double,3>;
constexpr RGB neutral{1.,1.,1.};
constexpr const char* channels[]{"redMultiplier","greenMultiplier","blueMultiplier"};
struct Saved {
    int original = unchanged, written = unchanged;
    RGB old = neutral, applied = neutral;
    bool adjusted = false;
    std::optional<unsigned> inlineRevision;
};
inline bool object(const Value& parent, const char* name, Value& value) {
    return parent.IsObject() && parent.GetMember(name,&value) && value.IsObject();
}
inline bool readRGB(const Value& value, RGB& rgb) {
    for (int i=0;i<3;++i) {
        Value ch;
        if (!value.GetMember(channels[i],&ch)) return false;
        if (ch.IsNumber()) rgb[i] = ch.GetNumber();
        else if (ch.IsInt()) rgb[i] = ch.GetInt();
        else if (ch.IsUInt()) rgb[i] = ch.GetUInt();
        else return false;
        if (!std::isfinite(rgb[i])) return false;
    }
    return true;
}
inline bool nearRGB(const RGB& a, const RGB& b) {
    for (int i=0;i<3;++i) if (std::abs(a[i]-b[i]) > .005) return false;
    return true;
}
inline void adjust(Value& field, Saved& state, bool restore) {
    Value transform, local, parent, ancestor, combined;
    RGB have, want = neutral;
    if (!object(field,"transform",transform) || !object(transform,"colorTransform",local) ||
        !readRGB(local,have)) return;
    if (state.adjusted && !nearRGB(have,state.applied)) state.adjusted = false;
    if (restore) {
        if (!state.adjusted) return;
        want = state.old;
    } else {
        RGB inherited;
        if (object(field,"parent",parent) && object(parent,"transform",ancestor) &&
            object(ancestor,"concatenatedColorTransform",combined) && readRGB(combined,inherited)) {
            for (int i=0;i<3;++i) want[i] = compensate(inherited[i]);
        }
    }
    if (nearRGB(have,want)) return;
    for (int i=0;i<3;++i)
        if (!local.SetMember(channels[i],Value(want[i]))) return;
    if (!transform.SetMember("colorTransform",local)) return;
    if (!state.adjusted) state.old = have;
    state.applied = want;
    state.adjusted = !restore;
}
inline bool paint(Value& field, const Value& data, Page page, Saved& saved, bool clear) {
    Value label, current;
    int tint = unchanged;
    if (!clear && data.IsObject() && data.GetMember("text",&label) && label.IsString()) {
        const auto* name = label.GetString();
        if (name && *name) {
            std::lock_guard lock(mutex);
            tint = cache[page].lookup(name);
        }
    }
    if (tint == unchanged && saved.written == unchanged) return false;
    if (!field.GetMember("textColor",&current)) return false;
    const auto rgbNow = rowIndex(current,0x1000000u);
    if (!rgbNow) return false;
    const int old = static_cast<int>(*rgbNow);
    if (tint == unchanged) {
        if (saved.written == old && saved.original >= 0 && old != saved.original)
            field.SetMember("textColor",Value(saved.original));
        adjust(field,saved,true);
        saved = {};
        return false;
    }
    if (old != saved.written) saved.original = old;
    if (old != tint && !field.SetMember("textColor",Value(tint))) return false;
    saved.written = tint;
    adjust(field,saved,false);
    return true;
}
inline bool child(Value& parent, const char* name, Value& out) {
    if (object(parent,name,out)) return true;
    Value arg(name);
    return parent.IsObject() && parent.HasMember("getChildByName") &&
           parent.Invoke("getChildByName",&out,&arg,1) && out.IsObject();
}
inline unsigned quickRows(RE::HUDMenu& menu, std::array<Saved,16>& saved, bool clear) {
    Value center, widget, list;
    if (!child(menu.menuObj,"CenterGroup_mc",center) && menu.uiMovie)
        menu.uiMovie->GetVariable(&center,"_root.CenterGroup_mc");
    if (!child(center,"QuickContainerWidget_mc",widget) &&
        !child(menu.menuObj,"QuickContainerWidget_mc",widget)) return 0;
    if (!child(widget,"ListItems_mc",list)) return 0;
    unsigned revision;
    {
        std::lock_guard lock(mutex);
        revision = displayRevision;
    }
    unsigned painted = 0;
    for (unsigned i=0;i<saved.size();++i) {
        Value row, data, field;
        auto keyName = "ItemText" + std::to_string(i);
        if (!child(list,keyName.c_str(),row)) break;
        // The inline renderer also runs on every selection/data change.
        // Only ask it to redraw after a new index arrives. Do not restore
        // stale colors from this slot over a recycled inline row.
        if (row.HasMember("lbDrawQuick")) {
            auto& slot = saved[i];
            if (clear) slot = {};
            else if (slot.inlineRevision != revision &&
                     row.Invoke("lbDrawQuick",nullptr,nullptr,0)) slot.inlineRevision = revision;
            continue;
        }
        if (!object(row,"ItemName_tf",field)) continue;
        if (!clear && !row.GetMember("data",&data)) data = Value{};
        if (paint(field,data,quick,saved[i],clear)) ++painted;
    }
    return painted;
}
inline std::atomic_bool queued{};
inline void schedule(Time::time_point now, Owners chest, bool clear) {
    static bool cleanup = false;
    static Time::time_point due{};
    unsigned targetRevision;
    bool targeted;
    {
        std::lock_guard lock(mutex);
        targetRevision = hudRevision;
        targeted = !clear && static_cast<bool>(hud);
    }
    bool needed = targeted || chest != Owners{};
    if ((!needed && !cleanup) || now < due) return;
    auto tasks = F4SE::GetTaskInterface();
    if (!tasks || queued.exchange(true)) return;
    due = now + 75ms;
    cleanup = needed;
    tasks->AddUITask([epoch = generation.load(),chest,targetRevision,targeted,clear] {
        struct Done { ~Done() { queued = false; } } done;
        if (!active || generation.load() != epoch) return;
        auto ui = RE::UI::GetSingleton();
        if (!ui) return;
        // Keep plain color values only. Never hold movie objects across frames.
        static std::array<Saved,16> quickSaved{};
        static std::array<Saved,128> otherSaved{};
        static unsigned lastQuick = 0, lastOther = 0;
        static auto seenEpoch = epoch;
        if (seenEpoch != epoch) {
            seenEpoch = epoch;
            quickSaved = {};
            otherSaved = {};
            lastQuick = lastOther = 0;
        }
        bool current;
        {
            std::lock_guard lock(mutex);
            current = targetRevision == hudRevision;
        }
        unsigned q = 0, c = 0;
        auto transfer = ui->GetMenu<RE::ContainerMenu>();
        if (transfer && transfer->OnStack() && !transfer->menuOpening && !transfer->suppressed &&
            (clear || inventoryOwners(*transfer.get()) == chest)) {
            Value list;
            if (object(transfer->menuObj,"ContainerList_mc",list)) {
                c = visitVisible(list,[&](unsigned i,Value& row,Value& entry) {
                    Value field;
                    // Patched transfer rows own both their fill and their outline.
                    // A second writer here could restore the previous item's tint.
                    if (row.HasMember("lbInlineColors")) return false;
                    return i < otherSaved.size() && object(row,"textField",field) &&
                           paint(field,entry,container,otherSaved[i],clear);
                });
            }
        } else if (!transfer || !transfer->OnStack()) otherSaved = {};
        if (current && (targeted || std::any_of(quickSaved.begin(),quickSaved.end(),
                [](const Saved& s) { return s.written != unchanged; }))) {
            auto menu = ui->GetMenu<RE::HUDMenu>();
            if (menu && menu->OnStack() && menu->uiMovie)
                q = quickRows(*menu,quickSaved,!targeted);
        }
        if (debug && (lastQuick != q || lastOther != c))
            REX::INFO("Loot label colors: QuickLoot {} Transfer {}",q,c);
        if (current) lastQuick = q;
        lastOther = c;
    });
}
} // namespace labels
