#pragma once
#include "core.hpp"
#include <cctype>
#include <string>
#include <string_view>
#include <unordered_map>

namespace lootbeams::menucolor {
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
    return rgb(palette(static_cast<unsigned>(rating->tier)));
}
// Match the underlying game display name whether B21 places its star run
// before or after the label. Normalize ASCII case and repeated whitespace,
// but preserve item counts, embedded symbols, and all other suffixes.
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
        auto it = entries.find(key(label));
        return it == entries.end() ? unchanged : it->second;
    }
};
}
