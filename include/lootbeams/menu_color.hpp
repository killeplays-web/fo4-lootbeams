#pragma once
#include "core.hpp"
#include <string>
#include <string_view>
#include <unordered_map>

namespace lootbeams::menucolor {
constexpr int unchanged = -1;
constexpr int rgb(Color color) {
    auto channel = [](float v) { return int(std::clamp(v, 0.f, 1.f) * 255.f + .5f); };
    return (channel(color.r) << 16) | (channel(color.g) << 8) | channel(color.b);
}
// B21 may move the star run from the front to the end of the label.
// Never strip arbitrary suffixes, counts, tags or embedded symbols.
inline std::string key(std::string_view name) {
    constexpr std::string_view star = "\xE2\x98\x85";
    while (!name.empty()) {
        if (name.front() == ' ') name.remove_prefix(1);
        else if (name.back() == ' ') name.remove_suffix(1);
        else if (name.starts_with(star)) name.remove_prefix(star.size());
        else if (name.ends_with(star)) name.remove_suffix(star.size());
        else break;
    }
    return std::string(name);
}
struct Index {
    std::unordered_map<std::string, int> entries;
    void add(std::string_view label, int color) {
        auto id = key(label);
        if (id.empty()) return;
        auto [it, inserted] = entries.try_emplace(std::move(id), color);
        if (!inserted && it->second != color) it->second = unchanged;
    }
    int lookup(std::string_view label) const {
        auto it = entries.find(key(label));
        return it == entries.end() ? unchanged : it->second;
    }
};
}
