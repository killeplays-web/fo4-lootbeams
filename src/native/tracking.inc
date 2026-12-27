// Callbacks only copy IDs. Resolve forms and touch 3D on the F4SE task thread.
using Clock = std::chrono::steady_clock;
struct Change {
    RE::TESFormID id;
    bool remove, drop;
};
struct Events final : RE::BSTEventSink<RE::TESObjectLoadedEvent>,
                      RE::BSTEventSink<RE::TESContainerChangedEvent> {
    std::mutex mutex;
    std::vector<Change> pending;
    bool overflow = false, registered = false;
    void queue(Change change) {
        if (!change.id || !active.load()) {
            return;
        }
        const auto epoch = generation.load();
        std::lock_guard lock(mutex);
        if (!active.load() || epoch != generation.load()) {
            return;
        }
        if (pending.size() < 2048) {
            pending.push_back(change);
        } else {
            overflow = true;
        }
    }
    RE::BSEventNotifyControl ProcessEvent(const RE::TESObjectLoadedEvent& e,
                                          RE::BSTEventSource<RE::TESObjectLoadedEvent>*) override {
        queue({e.formID, !e.loaded, false});
        return RE::BSEventNotifyControl::kContinue;
    }
    RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent& e,
                                          RE::BSTEventSource<RE::TESContainerChangedEvent>*) override {
        if (e.oldContainerFormID && e.newContainerFormID) {
            deathdrop::recordChange({e.oldContainerFormID, e.baseObjectFormID, false, 0, e.itemCount, e.uniqueID});
            deathdrop::recordChange({e.newContainerFormID, e.baseObjectFormID, false, 0, e.itemCount, e.uniqueID});
        }
        if (e.oldContainerFormID && !e.newContainerFormID) {
            deathdrop::recordChange({e.oldContainerFormID, e.baseObjectFormID, false, e.referenceFormID, e.itemCount, e.uniqueID});
        }
        queue({e.referenceFormID, e.newContainerFormID != 0,
               e.oldContainerFormID != 0 && !e.newContainerFormID});
        return RE::BSEventNotifyControl::kContinue;
    }
    void start() {
        if (registered) {
            return;
        }
        if (auto source = RE::TESObjectLoadedEvent::GetEventSource()) {
            source->RegisterSink(this);
        }
        if (auto source = RE::TESContainerChangedEvent::GetEventSource()) {
            source->RegisterSink(this);
        }
        registered = true;
    }
} events;
std::unordered_map<RE::TESFormID, RE::ObjectRefHandle> tracked;
std::unordered_map<Key, Clock::time_point> fresh;
struct Recent {
    RE::ObjectRefHandle handle;
    Clock::time_point expires;
};
std::unordered_map<RE::TESFormID, Recent> recent;
std::unordered_set<Key> sounded;
Clock::time_point nextWorld{}, nextSelection{};
RE::TESFormID cellID = 0;
void resetTracking() {
    tracked.clear();
    fresh.clear();
    recent.clear();
    sounded.clear();
    snapshot.clear();
    reported.clear();
    nextWorld = {};
    nextSelection = {};
    cellID = 0;
    std::lock_guard lock(events.mutex);
    events.pending.clear();
    events.overflow = false;
}
bool track(RE::TESObjectREFR* ref, bool dropped) {
    if (!ref || !options.supports(ref->GetObjectReference()) || ref->IsDeleted() || ref->IsDisabled()) {
        return false;
    }
    auto h = ref->GetHandle();
    if (!h || (!tracked.contains(ref->GetFormID()) && tracked.size() >= 4096)) {
        return false;
    }
    tracked[ref->GetFormID()] = h;
    if (dropped) {
        auto now = Clock::now();
        fresh.try_emplace(h.get_handle(), now);
        if (recent.size() < 256) {
            recent[ref->GetFormID()] = {h, now + 30s};
        }
    }
    return true;
}
void refresh(Clock::time_point now) {
    static std::vector<Change> batch;
    batch.clear();
    {
        std::lock_guard lock(events.mutex);
        batch.swap(events.pending);
        if (events.overflow) {
            nextWorld = {};
            events.overflow = false;
        }
    }
    if (now >= nextWorld) {
        if (auto tes = RE::TES::GetSingleton()) {
            tracked.clear();
            tes->ForEachReference([](RE::TESObjectREFR* ref) {
                track(ref, false);
                return RE::BSContainer::ForEachResult::kContinue;
            });
            for (auto& [id, entry] : recent) {
                auto ref = entry.handle.get();
                if (entry.expires > now && ref && ref->GetFormID() == id) {
                    track(ref.get(), false);
                }
            }
            nextWorld = now + 5s;
            nextSelection = {};
        }
    }
    for (auto& event : batch) {
        if (event.remove) {
            recent.erase(event.id);
            auto it = tracked.find(event.id);
            if (it != tracked.end()) {
                auto key = it->second.get_handle();
                visual::weaponAnchors.erase(key);
                fresh.erase(key);
                sounded.erase(key);
                tracked.erase(it);
                nextSelection = {};
            }
        } else if (track(RE::TESForm::GetFormByID<RE::TESObjectREFR>(event.id), event.drop)) {
            nextSelection = {};
        }
    }
    for (auto h : deathdrop::droppedHandles) {
        if (auto r = h.get()) {
            if (track(r.get(), true)) {
                nextSelection = {};
            }
        }
    }
    deathdrop::droppedHandles.clear();
    if (now < nextSelection) {
        return;
    }
    std::erase_if(recent, [&](auto& e) { return now >= e.second.expires; });
    std::erase_if(fresh, [&](auto& e) { return now - e.second > 2s; });
    std::erase_if(sounded, [](auto key) { return !fresh.contains(key); });
    scan(now);
    if (snapshot.empty()) {
        visual::weaponAnchors.clear();
    }
    nextSelection = now + 250ms;
}
