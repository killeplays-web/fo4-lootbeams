#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>
#include <unordered_map>

namespace lootbeams::deathdrop {
// Stack indices and engine pointers are valid only for the current inventory read.
struct Identity {
    std::vector<std::uint32_t> mods;
    std::uint32_t owner{};
    std::uint16_t unique{};
    bool quest{};
    std::string customName{};
    bool operator==(const Identity&) const = default;
};
struct Stack {
    Identity key;
    std::uint32_t count;
    bool equipped;
    std::uint8_t slots{};
    bool temporary{};
    bool locked{};
    bool operator==(const Stack&) const = default;
};
using Stacks = std::vector<Stack>;

// One weapon identity can span several stacks (for example 1 equipped + 2 loose)
// or sit in a single stack, so copies are always counted across stacks.
inline std::uint32_t total(const Stacks& stacks, const Identity& key) {
    std::uint32_t sum = 0;
    for (auto& s : stacks) {
        if (!s.temporary && s.key == key) sum += s.count;
    }
    return sum;
}
inline unsigned equippedRows(const Stacks& stacks, const Identity& key) {
    return static_cast<unsigned>(std::count_if(stacks.begin(), stacks.end(),
        [&](const auto& s) { return !s.temporary && s.equipped && s.key == key; }));
}
inline bool hasEquipped(const Stacks& stacks, const Identity& key) {
    return equippedRows(stacks, key) != 0;
}
// Keep physical indices intact. Temporary menu entries must never count as real copies.
inline bool sameState(const Stacks& a, const Stacks& b, const Identity& key) {
    if (total(a, key) != total(b, key) || equippedRows(a, key) != equippedRows(b, key)) return false;
    for (const auto& s : a) {
        if (s.key != key || (!s.equipped && !s.temporary && !s.locked)) continue;
        auto count = [&](const Stacks& rows) {
            unsigned n = 0;
            for (const auto& row : rows)
                if (row.key == key && row.equipped == s.equipped && row.slots == s.slots &&
                    row.temporary == s.temporary && row.locked == s.locked)
                    n += (row.temporary || row.locked) ? row.count : 1u;
            return n;
        };
        if (count(a) != count(b)) return false;
    }
    return true;
}
inline bool readable(const Stacks& stacks) {
    return stacks.size() <= 32 &&
           std::all_of(stacks.begin(), stacks.end(), [](const auto& s) { return s.count != 0 && s.count <= 32767; });
}

struct SparePlan {
    Stacks expected;
    std::optional<Identity> keep;
    // Stack layout may change; identity totals and presence of equip flags must agree.
    bool matches(const Stacks& now) const {
        if (!readable(now) || !readable(expected)) return false;
        for (const auto& s : now)
            if (!sameState(now, expected, s.key)) return false;
        for (const auto& s : expected)
            if (!sameState(expected, now, s.key)) return false;
        return true;
    }
    std::uint32_t available(const Stack& s) const {
        if (!s.count || s.key.quest || s.temporary || s.locked) return 0;
        const bool kept = keep && *keep == s.key;
        if (s.equipped) return kept ? s.count - 1 : 0;
        // The reserved copy comes out of the equipped stack when there is one.
        if (!kept || hasEquipped(expected, s.key)) return s.count;
        return std::min(s.count, total(expected, s.key) - 1);
    }
    // Called only after the engine reports the requested inventory delta.
    bool consume(const Stack& stack, std::uint32_t count) {
        auto it = std::find(expected.begin(), expected.end(), stack);
        if (it == expected.end() || !count || count != available(*it)) return false;
        it->count -= count;
        if (!it->count) expected.erase(it);
        return true;
    }
};

struct LiveHand {
    std::uint32_t base{};
    Stacks before;
    std::uint64_t revision{};
    std::optional<Identity> actual{};

    // Only the equipped identity may have lost a copy, and only one. Changes to
    // other identities or new identities are rejected.
    std::optional<SparePlan> reconcile(const Stacks& now) const {
        if (!base || !readable(before) || !readable(now)) return {};
        const Stack* hand = nullptr;
        for (auto& s : before) {
            if (actual ? s.key != *actual : !s.equipped) continue;
            if (hand && hand->key != s.key) return {};
            hand = &s;
        }
        if (!hand) return {};
        for (auto& s : now) {
            if (!total(before, s.key) || (s.equipped && s.key != hand->key)) return {};
        }
        for (auto& s : before) {
            if (s.key != hand->key && total(now, s.key) != total(before, s.key)) return {};
        }
        const auto had = total(before, hand->key);
        const auto has = total(now, hand->key);
        if (has != had && has != had - 1) return {};
        SparePlan plan{now, {}};
        // Keep one if nothing left yet, or if the remainder is still flagged equipped.
        if (has && (has == had || hasEquipped(now, hand->key))) plan.keep = hand->key;
        return plan;
    }
};

// Creature-only loot has no hand weapon to identify. Humanoid and robotic
// race markers take precedence on hybrid/modded races.
constexpr bool creatureLoot(bool creature, bool bug, bool humanoid, bool robot) {
    return (creature || bug) && !humanoid && !robot;
}

using Inventory = std::unordered_map<std::uint32_t, Stacks>;

// Verify a debit against every identity, allowing the engine to reorder stacks.
inline bool debited(Stacks expected, std::size_t index, std::uint32_t n, const Stacks& after) {
    if (!readable(expected) || index >= expected.size() || expected[index].temporary || expected[index].locked || !n || n > expected[index].count) return false;
    expected[index].count -= n;
    // Removing one copy may clear the equipped bit on the remainder.
    // Allow only this transition, never a move to a different slot or identity.
    if (!expected[index].count) {
        expected.erase(expected.begin() + index);
    } else if (expected[index].equipped && equippedRows(expected,expected[index].key) == 1 &&
               !hasEquipped(after,expected[index].key)) {
        expected[index].equipped = false;
        expected[index].slots = 0;
    }
    return SparePlan{expected, {}}.matches(after);
}

inline bool worldMatch(const Stacks& before, const Stacks& now, const Identity& world) {
    if (!readable(before) || !readable(now) || world.quest) return false;
    const auto count = total(before, world);
    if (!count || total(now, world) != count - 1 || equippedRows(before, world) != 1 ||
        equippedRows(now, world) > 1) return false;
    for (const auto& s : before)
        if (s.key != world && !sameState(before, now, s.key)) return false;
    for (const auto& s : now)
        if (s.key != world && !sameState(now, before, s.key)) return false;
    return true;
}

// Decide the reservation against the stable inventory ONCE. Our own removals
// must never look like a new, unconfirmed vanilla drop on the next iteration.
inline unsigned availableLoot(const Stack& s, const Stacks& now, const Stacks& before,
                              bool armor, bool confirmed, bool settled, const Stacks& stable) {
    if (s.key.quest || s.locked || s.temporary || !s.count ||
        !readable(now) || !readable(before) || !readable(stable)) return 0;
    if (armor) return s.count;
    const auto had = total(before, s.key);
    const auto initial = total(stable, s.key);
    const auto left = total(now, s.key);
    if (!left || left > initial || (had && initial > had)) return 0;
    if (equippedRows(stable, s.key) > 1 || equippedRows(before, s.key) > 1) return 0;
    // A confirmed native link accounts for the hand even when the engine
    // retains its equip flag on the rest of the stack.
    if (confirmed && worldMatch(before, stable, s.key)) return s.count;
    // A dead actor can retain the equipped flag indefinitely when the game
    // skips its drop. Release the hand only if the whole base still balances,
    // with one known hand and no menu copies or changes to sibling stacks.
    if (s.equipped && settled && initial == had && equippedRows(before,s.key) == 1 &&
        std::none_of(stable.begin(),stable.end(),[](const Stack& row) {
            return row.temporary || row.locked;
        }) && SparePlan{before,{}}.matches(stable)) return s.count;
    if (s.equipped) return s.count - 1;
    if (!hasEquipped(before, s.key) || hasEquipped(now, s.key)) return s.count;
    if (settled && initial == had) return s.count;
    return std::min(s.count, left - 1);
}

struct DeathGuard {
    Inventory equipped;
    std::uint64_t since{};
    bool observed{};
    std::unordered_set<std::uint32_t> reserved;
    bool identified = false;
    std::optional<LiveHand> hand;
    bool conflict = false;
    bool creature = false;
    std::optional<std::uint64_t> creatureRevision;
    bool canDrop() const { return identified || creature; }

    // Identification is required only to reconcile a possibly vanilla-dropped
    // equipped base. Unrelated, unreserved inventory bases remain independently
    // eligible; their own stack-level checks still reject equipped/quest stacks.
    bool allows(std::uint32_t id, bool equipped) const {
        return !equipped && !reserved.contains(id);
    }

    void remember(std::uint32_t id, bool primary) {
        if (!id) return;
        reserved.insert(id);
        identified |= primary;
        if (primary && hand && hand->base != id) conflict = true;
    }
};
}  // namespace lootbeams::deathdrop
