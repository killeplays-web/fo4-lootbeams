using Pickup = items::Kind;
template <class T>
Pickup identifyPickup(T& item) {
    items::Markers markers;
    if constexpr (std::is_base_of_v<RE::BGSKeywordForm, T>) {
        item.ForEachKeyword([&](RE::BGSKeyword* keyword) {
            if (auto name = keyword->formEditorID.c_str(); name && *name) markers.keyword(name);
            return RE::BSContainer::ForEachResult::kContinue;
        });
    }
    std::string metadata;
    for (auto s : {item.GetFormEditorID(), item.GetModel(), item.GetFullName()}) {
        if (s && *s) {
            metadata += s;
            metadata += '\n';
        }
    }
    bool addictive = false;
    if constexpr (std::is_same_v<T, RE::AlchemyItem>) {
        addictive = item.data.addictionItem && item.data.addictionChance > 0;
    }
    return markers.identify(std::is_same_v<T, RE::AlchemyItem>, std::is_same_v<T, RE::TESObjectBOOK>,
                            addictive, std::move(metadata));
}
struct LootOptions {
    using Forms = std::unordered_set<RE::TESFormID>;
    bool armor = false, ammo = false, onlyLegendary = false, sound = false;
    loot::RollThresholds thresholds;
    Forms blocked, collectibles;
    std::array<bool, static_cast<unsigned>(Pickup::none)> enabled{};
    std::unordered_map<RE::TESFormID, Pickup> cache;

    static void readForms(const settings::Values& values, const char* key, Forms& forms) {
        forms.clear();
        auto it = values.find(key);
        if (it == values.end()) {
            return;
        }
        auto data = RE::TESDataHandler::GetSingleton();
        std::istringstream list(it->second);
        for (std::string token; std::getline(list, token, ',');) {
            auto entry = loot::parse(token);
            if (!entry) {
                continue;
            }
            if (entry->plugin.empty()) {
                forms.insert(entry->id);
            } else if (data) {
                auto file = data->LookupModByName(entry->plugin);
                if (!file || file->compileIndex == 0xFF ||
                    (file->compileIndex == 0xFE && entry->id > 0xFFF)) {
                    continue;
                }
                auto id = data->LookupFormID(entry->id, entry->plugin);
                if (id) {
                    forms.insert(id);
                }
            }
        }
    }
    void load(const settings::Values& values) {
        auto on = [&](const char* key, int fallback = 0) {
            return settings::number(values, key, fallback, 0, 1) != 0;
        };
        armor = on("main:bArmor");
        ammo = on("main:bAmmo");
        enabled = {on("main:bMagazines", 1), on("main:bBobbleheads", 1), on("main:bRecipes", 1),
                   on("main:bOtherCollectibles", 1), on("main:bMedicine", 1), on("main:bFood", 1),
                   on("main:bDrugs", 1)};
        onlyLegendary = on("main:bLegendaryOnly");
        sound = on("main:bLegendarySound");
        thresholds.seraph = settings::number(values, "main:iSeraphPercent", 25, 1, 199);
        thresholds.pearl = settings::number(values, "main:iPearlPercent", 50, 2, 200);
        readForms(values, "main:sblacklist", blocked);
        readForms(values, "main:scollectibles", collectibles);
        cache.clear();
    }
    Pickup pickup(RE::TESBoundObject& obj) {
        auto id = obj.GetFormID();
        if (auto it = cache.find(id); it != cache.end()) return it->second;
        Pickup kind;
        if (collectibles.contains(id)) {
            kind = Pickup::other;
        } else if (id == 0x1A71E8 || id == 0x51388 || (id >= 0x178B1E && id <= 0x178B22)) {
            // Base game recipe notes and brewing tapes may lose their editor IDs at runtime.
            kind = Pickup::recipe;
        } else if (auto book = obj.As<RE::TESObjectBOOK>()) {
            kind = identifyPickup(*book);
        } else if (auto misc = obj.As<RE::TESObjectMISC>()) {
            kind = identifyPickup(*misc);
        } else if (auto aid = obj.As<RE::AlchemyItem>()) {
            kind = identifyPickup(*aid);
        } else if (auto tape = obj.As<RE::BGSNote>()) {
            kind = identifyPickup(*tape);
        } else {
            return Pickup::none;
        }
        if (id && !obj.IsCreated()) cache.emplace(id, kind);
        return kind;
    }
    bool supports(RE::TESBoundObject* obj) {
        if (!obj || blocked.contains(obj->GetFormID())) return false;
        if (obj->As<RE::TESObjectWEAP>()) return true;
        if (obj->As<RE::TESObjectARMO>()) return armor;
        if (onlyLegendary) return false;
        if (obj->As<RE::TESAmmo>()) return ammo;
        auto kind = pickup(*obj);
        return kind != Pickup::none && enabled[static_cast<unsigned>(kind)];
    }
} options;

float protection(const RE::TESObjectARMO::InstanceData& data) {
    float total = data.rating;
    if (data.damageTypes) {
        for (auto& entry : *data.damageTypes) total += static_cast<float>(entry.second.i);
    }
    return total;
}
Rating armorRating(RE::TESObjectARMO& armor, const RE::ExtraDataList* extra,
                   const RE::TBO_InstanceData* stackData) {
    auto rating = loot::byValue(armor.armorData.value, legendary(extra));
    if (stackData && rating.tier == Tier::legendary) {
        auto data = static_cast<const RE::TESObjectARMO::InstanceData*>(stackData);
        return options.thresholds.promote(rating, protection(armor.armorData), protection(*data));
    }
    if (extra && rating.tier == Tier::legendary) {
        auto instance = extra->GetByType<RE::ExtraInstanceData>();
        if (instance && instance->base == &armor && instance->data) {
            auto data = static_cast<const RE::TESObjectARMO::InstanceData*>(instance->data.get());
            return options.thresholds.promote(rating, protection(armor.armorData), protection(*data));
        }
    }
    return rating;
}
std::optional<Rating> classify(RE::TESBoundObject* obj, const RE::ExtraDataList* extra,
                               const RE::TBO_InstanceData* stackData = nullptr) {
    if (!options.supports(obj)) {
        return {};
    }
    if (auto w = obj->As<RE::TESObjectWEAP>()) {
        if (!weaponfilter::eligible(*w, extra, false)) {
            return {};
        }
        const auto& d = stackData ? *static_cast<const RE::TESObjectWEAP::InstanceData*>(stackData)
                                  : weaponfilter::instance(*w, extra);
        auto s = stats(d);
        const bool modified = &d != &w->weaponData;
        auto base = modified ? stats(w->weaponData) : s;
        auto improvementScore = modified ? improvement(base, s) : std::nullopt;
        auto rating = rate(calibration.evaluate(category(*w, d), s, improvementScore, legendary(extra)));
        return options.thresholds.promote(rating, base.damage.value_or(0), s.damage.value_or(0));
    }
    if (auto armor = obj->As<RE::TESObjectARMO>()) return armorRating(*armor, extra, stackData);
    if (obj->As<RE::TESAmmo>()) {
        return Rating{Tier::common, 0.f, 1.f};
    }
    return Rating{items::beam(options.pickup(*obj)), 0.f, 1.f};
}
void soundDrop(RE::TESBoundObject* obj, RE::NiPoint3 position) {
    auto manager = RE::BSAudioManager::GetSingleton();
    if (!manager) {
        return;
    }
    RE::BGSSoundDescriptorForm* descriptor = nullptr;
    if (auto w = obj->As<RE::TESObjectWEAP>()) {
        descriptor = w->pickupSound;
    }
    if (auto armor = obj->As<RE::TESObjectARMO>()) {
        descriptor = armor->pickupSound;
    }
    RE::BSSoundHandle handle{};
    if (descriptor && manager->GetSoundHandle(handle, descriptor, 0.f, 0) && handle.IsValid()) {
        handle.SetPosition(position);
        handle.Play();
    }
}
