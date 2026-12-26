#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include <unordered_set>
#include <vector>

namespace lootbeams::deathdrop {
// Stack indices and engine pointers are valid only for the current inventory read.
struct Identity {
    std::vector<std::uint32_t> mods;
    std::uint32_t owner{};
    std::uint16_t unique{};
    bool quest{};
    bool operator==(const Identity&) const = default;
};
struct Stack {
    Identity key;
    std::uint32_t count;
    bool equipped;
};
using Stacks = std::vector<Stack>;

inline const Stack* findStack(const Stacks& stacks, const Identity& key) {
    auto it = std::find_if(stacks.begin(), stacks.end(), [&](const auto& s) { return s.key == key; });
    return it == stacks.end() ? nullptr : &*it;
}
inline bool unambiguous(const Stacks& stacks) {
    if (stacks.size() > 32) return false;
    for (auto& s : stacks) {
        if (!s.count || findStack(stacks, s.key) != &s) return false;
    }
    return true;
}

struct SparePlan {
    Stacks expected;
    std::optional<Identity> keep;
    bool matches(const Stacks& now) const {
        if (now.size() != expected.size() || !unambiguous(now)) return false;
        for (auto& s : now) {
            auto prior = findStack(expected, s.key);
            if (!prior || prior->count != s.count || prior->equipped != s.equipped) return false;
        }
        return true;
    }
    std::uint32_t available(const Stack& s) const {
        if (!s.count || s.key.quest) return 0;
        if (keep && *keep == s.key) return s.count - 1;
        return s.equipped ? 0 : s.count;
    }
    // Called only after the engine reports the requested inventory delta.
    bool consume(const Identity& key, std::uint32_t count) {
        for (auto it = expected.begin(); it != expected.end(); ++it) {
            if (it->key != key) continue;
            if (!count || count != available(*it)) return false;
            it->count -= count;
            if (!it->count) expected.erase(it);
            return true;
        }
        return false;
    }
};

struct LiveHand {
    std::uint32_t base{};
    Stacks before;
    std::uint64_t revision{};

    // Only the equipped stack may have lost a copy. No changes to unrelated
    // stacks, new identities, duplicate keys or ambiguous merges are accepted.
    std::optional<SparePlan> reconcile(const Stacks& now) const {
        if (!base || !unambiguous(before) || !unambiguous(now)) return {};
        bool seen = false;
        std::size_t matched = 0;
        SparePlan plan{now, {}};
        for (auto& s : before) {
            auto current = findStack(now, s.key);
            if (current) ++matched;
            if (!s.equipped) {
                if (!current || current->equipped || current->count != s.count) return {};
                continue;
            }
            if (seen) return {};
            seen = true;
            auto count = current ? current->count : 0u;
            if (count == s.count) {
                plan.keep = s.key;
            } else if (count != s.count - 1 || (current && current->equipped)) {
                return {};
            }
        }
        if (!seen || matched != now.size()) return {};
        return plan;
    }
};

struct DeathGuard {
    std::unordered_set<std::uint32_t> reserved;
    bool identified = false;
    std::optional<LiveHand> hand;
    bool conflict = false;

    void remember(std::uint32_t id, bool primary) {
        if (!id) return;
        reserved.insert(id);
        identified |= primary;
        if (primary && hand && hand->base != id) conflict = true;
    }
    bool allows(std::uint32_t id, bool equipped) const {
        return identified && !equipped && !reserved.contains(id);
    }
};
}  // namespace lootbeams::deathdrop
