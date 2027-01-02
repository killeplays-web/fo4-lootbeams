// Debug-only, game-thread samples. Never retain a menu, its input layer,
// or a GFx object between samples. The engine owns the input restrictions.
namespace benchtrace {
struct State {
    bool stacked{}, queued{}, hiding{}, text{}, keyboard{}, confirm{}, inspect{};
    bool operator==(const State&) const = default;
};
struct Trace {
    State last{};
    bool sampled{};
    Time::time_point next{};
    unsigned remaining{};
    bool warned{};
};
inline Trace trace;

inline void sample(RE::UI& ui, Time::time_point now) {
    if (!debug.load(std::memory_order_relaxed)) {
        trace = {};
        return;
    }
    State state;
    int layer = -1;
    {
        auto menu = ui.GetMenu<RE::ExamineMenu>();
        state.stacked = menu && menu->OnStack();
        if (state.stacked) {
            state.queued = menu->queueHide;
            state.hiding = menu->hiding;
            state.text = menu->textEntry;
            state.keyboard = menu->virtualKeyboardPendingEvt;
            state.inspect = menu->inspectMode;
            if (menu->inputLayer) layer = static_cast<int>(menu->inputLayer->layerID);
        }
    }
    if (trace.sampled && !state.stacked && !trace.last.stacked && !trace.remaining) return;
    state.confirm = ui.GetMenuOpen(RE::BSFixedString("ExamineConfirmMenu"));
    const char* event = nullptr;
    if (state.stacked) {
        trace.remaining = 0;
        if (state != trace.last) {
            event = trace.last.stacked ? "state" : "open";
            trace.next = now + 2s;
            trace.warned = false;
        } else if ((state.queued || state.hiding) && now >= trace.next && !trace.warned) {
            event = "still-closing";
            trace.warned = true;
        }
    } else if (!trace.sampled) {
        event = "baseline";
    } else if (trace.last.stacked) {
        event = "off-stack";
        trace.next = now + 250ms;
        trace.remaining = 2;
    } else if (now >= trace.next) {
        event = --trace.remaining ? "follow-up" : "settled";
        trace.next = now + 1750ms;
    }
    trace.sampled = true;
    trace.last = state;
    if (!event) return;

    auto controls = RE::PlayerControls::GetSingleton();
    auto map = RE::ControlMap::GetSingleton();
    unsigned users = 0, other = 0;
    auto manager = RE::BSInputEnableManager::GetSingleton();
    if (manager) {
        RE::BSAutoLock lock(manager->cacheLock);
        users = static_cast<unsigned>(manager->cachedInputUserEventsFlags.get());
        other = static_cast<unsigned>(manager->cachedOtherInputEventsFlags.get());
    }
    REX::INFO("WorkbenchExit {} stacked={} queueHide={} hiding={} inspect={} confirm={} "
              "text={} keyboard={} menuLayer={} menuMode={} blockPlayerInput={} "
              "textCount={} ignoreKBM={} masksAvailable={} user={:08X} other={:08X}",
              event, state.stacked, state.queued, state.hiding, state.inspect, state.confirm,
              state.text, state.keyboard, layer, ui.menuMode, controls ? int(controls->blockPlayerInput) : -1,
              map ? int(map->byTextEntryCount) : -1, map ? int(map->ignoreKeyboardMouse) : -1,
              manager != nullptr, users, other);
}
} // namespace benchtrace
