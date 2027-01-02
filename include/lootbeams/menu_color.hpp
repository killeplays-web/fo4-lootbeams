#pragma once
#include "core.hpp"
#include <cctype>
#include <string>
#include <string_view>
#include <unordered_map>

namespace lootbeams::menucolor {
// Scaleform can expose a row index as int, uint or Number. Reject hidden
// rows (-1 / INT_MAX), fractional indices and non-numeric values.
template <class Value>
std::optional<std::uint32_t> rowIndex(const Value& value, std::uint32_t limit) {
    double n;
    if (value.IsUInt()) n = value.GetUInt();
    else if (value.IsInt()) n = value.GetInt();
    else if (value.IsNumber()) n = value.GetNumber();
    else return {};
    if (!(n >= 0 && n < limit) || n != std::floor(n)) return {};
    return static_cast<std::uint32_t>(n);
}

// Called on the movie thread with the current list. A filtered/scrolled
// entry's itemIndex is not its clipIndex. Check both directions before
// asking the existing renderer to paint it. Never rebuild the data provider.
template <class Value, class Visitor>
unsigned visitVisible(Value& list, Visitor visit) {
    Value capacity, entries;
    if (!list.IsObject() || !list.GetMember("numListItems",&capacity) ||
        !list.GetMember("entryList",&entries) || !entries.IsArray()) return 0;
    const auto count = rowIndex(capacity,129);
    if (!count || !*count) return 0;
    const auto size = entries.GetArraySize();
    unsigned updated = 0;
    for (std::uint32_t i = 0; i < *count && i < size; ++i) {
        Value slot(i), clip, visible, index, entry, back;
        if (!list.Invoke("GetClipByIndex",&clip,&slot,1) || !clip.IsObject() ||
            !clip.GetMember("visible",&visible) || !visible.IsBoolean() || !visible.GetBoolean() ||
            !clip.GetMember("itemIndex",&index)) continue;
        auto item = rowIndex(index,size);
        if (!item || !entries.GetElement(*item,&entry) || !entry.IsObject() ||
            !entry.GetMember("clipIndex",&back) || rowIndex(back,*count) != i) continue;
        if (visit(i,clip,entry)) ++updated;
    }
    return updated;
}

template <class Value>
unsigned refreshVisible(Value& list) {
    return visitVisible(list,[&](unsigned,Value&,Value& entry) {
        return list.Invoke("UpdateEntry",nullptr,&entry,1);
    });
}

// Scaleform concatenates child and parent multipliers when drawing. Keep
// compensation local to the name. Never change a list, indicator or HUD group.
inline double compensate(double parent) {
    if (!std::isfinite(parent) || parent <= 0) return 1.0;
    return std::clamp(1.0 / parent, 0.125, 64.0);
}

constexpr int unchanged = -1;
constexpr int rgb(Color color) {
    auto channel = [](float v) { return int(std::clamp(v, 0.f, 1.f) * 255.f + .5f); };
    return (channel(color.r) << 16) | (channel(color.g) << 8) | channel(color.b);
}
// Resolve every classified beam tier through the caller's palette. The menu
// path uses this same adapter for weapons, armor, ammo, aid and collectibles.
template <class Palette>
inline int resolveColor(const std::optional<Rating>& rating, Palette&& palette) {
    if (!rating) return unchanged;
    const int tint = rgb(palette(static_cast<unsigned>(rating->tier)));
    // Near-white common-tier colors are visually indistinguishable from the
    // Pip-Boy's selected-row text on some interface themes. Do not force that
    // tint into the row: let the game's normal selected-state styling retain
    // its contrast. This affects menu text only; world beams keep their color.
    const auto r = (tint >> 16) & 0xff;
    const auto g = (tint >> 8) & 0xff;
    const auto b = tint & 0xff;
    if (r >= 230 && g >= 230 && b >= 230) return unchanged;
    return tint;
}
// Match the underlying game display name whether B21 places its star run
// before or after the label. Normalize ASCII case and repeated whitespace,
// but preserve item counts, embedded symbols, and all other suffixes.
inline bool ammoLabel(std::string_view token) {
    // Pip-Boy SWFs prepend the selected weapon's ammo type to its visible name.
    // The native inventory stack name does not include that decoration.
    constexpr std::string_view labels[]{
        ".38", ".44", ".45", ".45-70", ".308", "10mm", "5mm", "5.56", "7.62", "2mm",
        "2mm EC", "2mmEC", "2mm E.C.", "2mm electromagnetic cartridge",
        "fusion core", "plasma cartridge", "plasma", "cell", "fuel", ".50", ".50 cal",
        "5.56mm", "7.62mm", "shotgun shell", "syringe", "spike", "alien blaster round",
        "shell", "fusion cell", "flamer fuel", "cryo cell", "gamma round", "railway spike",
        "missile", "mini nuke", "cannonball", "harpoon"
    };
    auto equal = [](std::string_view a, std::string_view b) {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (std::tolower(static_cast<unsigned char>(a[i])) !=
                std::tolower(static_cast<unsigned char>(b[i]))) return false;
        }
        return true;
    };
    for (auto label : labels) if (equal(token,label)) return true;
    return false;
}
// Match the underlying game display name whether B21 places its star run
// before or after the label. Strip only known ammo labels in leading
// parentheses; keep arbitrary parenthetical custom names unchanged.
inline std::string key(std::string_view name) {
    constexpr std::string_view star = "\xE2\x98\x85";
    auto space = [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
    bool changed = true;
    while (changed && !name.empty()) {
        changed = false;
        while (!name.empty() && space(name.front())) {
            name.remove_prefix(1);
            changed = true;
        }
        if (name.starts_with(star)) {
            name.remove_prefix(star.size());
            changed = true;
            continue;
        }
        if (name.starts_with("(")) {
            const auto close = name.find(')');
            if (close != std::string_view::npos && ammoLabel(name.substr(1, close - 1))) {
                name.remove_prefix(close + 1);
                changed = true;
                continue;
            }
        }
        while (!name.empty() && space(name.back())) {
            name.remove_suffix(1);
            changed = true;
        }
        if (name.ends_with(star)) {
            name.remove_suffix(star.size());
            changed = true;
        }
    }

    std::string result;
    result.reserve(name.size());
    bool pendingSpace = false;
    for (unsigned char c : name) {
        if (space(static_cast<char>(c))) {
            pendingSpace = !result.empty();
            continue;
        }
        if (pendingSpace) result.push_back(' ');
        pendingSpace = false;
        result.push_back(c < 0x80 ? static_cast<char>(std::tolower(c)) : static_cast<char>(c));
    }
    return result;
}
enum class AddState { inserted, same, conflict };
struct AddResult {
    AddState state;
    int previous;
};
struct Index {
    std::unordered_map<std::string, int> entries;
    // A chest can contain the same display name at several legendary
    // ranks. Only use this tie breaker when the row supplies the rank.
    std::unordered_map<std::string, int> ranked;
    void addRanked(std::string_view label, int rank, int tint) {
        if (rank < 1 || rank > 5) return;
        auto id = key(label);
        if (id.empty()) return;
        id.push_back(static_cast<char>(rank));
        auto [it, inserted] = ranked.try_emplace(std::move(id), tint);
        if (!inserted && it->second != tint) it->second = unchanged;
    }
    std::unordered_map<std::string, int> itemStars;
    std::unordered_map<std::string, int> effectStars;
    AddResult add(std::string_view label, int color) {
        auto id = key(label);
        if (id.empty()) return {AddState::same, unchanged};
        auto [it, inserted] = entries.try_emplace(std::move(id), color);
        if (inserted) return {AddState::inserted, color};
        const int previous = it->second;
        if (previous == color) return {AddState::same, previous};
        // A name collision cannot safely identify which differently-rated
        // stack the Scaleform row represents. Preserve the veto and report it.
        it->second = unchanged;
        return {AddState::conflict, previous};
    }
    int lookup(std::string_view label) const {
        auto id = key(label);
        auto it = entries.find(id);
        if (it == entries.end()) return unchanged;
        if (it->second != unchanged || ranked.empty()) return it->second;
        constexpr std::string_view star = "\xE2\x98\x85";
        int rank = 0;
        while (!label.empty()) {
            if (label.back() == ' ' || label.back() == '\t') label.remove_suffix(1);
            else if (label.ends_with(star)) {
                label.remove_suffix(star.size());
                if (++rank > 5) return unchanged;
            } else break;
        }
        if (!rank) return unchanged;
        id.push_back(static_cast<char>(rank));
        auto match = ranked.find(id);
        return match == ranked.end() ? unchanged : match->second;
    }
    bool contains(std::string_view label) const { return entries.contains(key(label)); }
    static AddResult addCount(std::unordered_map<std::string, int>& target,
                              std::string_view label, int count) {
        auto id = key(label);
        if (id.empty() || count < 0) return {AddState::same, 0};
        auto [it, inserted] = target.try_emplace(std::move(id), count);
        if (inserted) return {AddState::inserted, count};
        const int previous = it->second;
        if (previous == count) return {AddState::same, previous};
        it->second = -1;
        return {AddState::conflict, previous};
    }
    AddResult addItemStars(std::string_view label, int count) { return addCount(itemStars, label, count); }
    AddResult addEffectStars(std::string_view label, int count) { return addCount(effectStars, label, count); }
    int lookupStars(std::string_view label, bool effect = false) const {
        const auto& map = effect ? effectStars : itemStars;
        auto it = map.find(key(label));
        return it != map.end() && it->second > 0 ? it->second : 0;
    }
    bool containsStars(std::string_view label, bool effect = false) const {
        const auto& map = effect ? effectStars : itemStars;
        return map.contains(key(label));
    }
    void clear() { entries.clear(); ranked.clear(); itemStars.clear(); effectStars.clear(); }
};
}
