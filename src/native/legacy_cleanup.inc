// Older saves can contain live effects. Only retire effects belonging to our ESP.
inline std::array<RE::BGSArtObject*, modelCount> artBases{};
inline std::uintptr_t artVtable = 0;
inline bool artABI = false;
inline bool isArtEffect(const RE::BSTempEffect* effect) {
    return effect && artABI && *reinterpret_cast<const std::uintptr_t*>(effect) == artVtable;
}
inline RE::BGSArtObject* artForm(RE::ModelReferenceEffect* effect) {
    if (!isArtEffect(effect)) {
        return nullptr;
    }
    RE::BGSArtObject* result = nullptr;
    std::memcpy(&result, reinterpret_cast<const std::byte*>(effect) + 0xB8, sizeof(result));
    return result;
}
inline void initArtABI() {
    if (artABI) {
        return;
    }
    REL::Relocation<std::uintptr_t> table{REL::ID(833957)};
    REL::Relocation<std::uintptr_t> get3d{REL::ID(2226486)}, position{REL::ID(2226489)},
        attached{REL::ID(2226495)};
    auto entries = reinterpret_cast<const std::uintptr_t*>(table.address());
    if (entries[0x2C] != get3d.address() || entries[0x40] != position.address() ||
        entries[0x42] != attached.address()) {
        REX::WARN("Native art ABI signature mismatch: legacy cleanup disabled");
        return;
    }
    artVtable = table.address();
    artABI = true;
}
inline void initArts() {
    initArtABI();
    auto data = RE::TESDataHandler::GetSingleton();
    if (!data) {
        return;
    }
    unsigned count = 0;
    for (unsigned i = 0; i < artBases.size(); ++i) {
        artBases[i] = data->LookupForm<RE::BGSArtObject>(0x980 + i, "LootBeams.esp");
        if (artBases[i]) {
            ++count;
        }
    }
    REX::INFO("Legacy save cleanup: {} / {} art records", count, artBases.size());
}
inline void sweepSavedArts() {
    // No other mod's effect is touched. Use the manager's locked traversal.
    if (auto lists = RE::ProcessLists::GetSingleton()) {
        lists->ForEachMagicTempEffect([](RE::BSTempEffect* base) {
            if (isArtEffect(base)) {
                auto e = static_cast<RE::ModelReferenceEffect*>(base);
                auto form = artForm(e);
                if (form && std::find(artBases.begin(), artBases.end(), form) != artBases.end()) {
                    e->finished = true;
                }
            }
            return RE::BSContainer::ForEachResult::kContinue;
        });
    }
}
