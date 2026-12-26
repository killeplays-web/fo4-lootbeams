#pragma once
#include <cstdint>
#include <unordered_set>

namespace lootbeams::deathdrop {
// Death can clear the equipped flag and reorder or merge stacks. Keep base IDs,
// never stack indices or extra-data pointers, between death notifications.
struct DeathGuard {
    std::unordered_set<std::uint32_t> reserved;
    bool identified = false;

    void remember(std::uint32_t id, bool primary) {
        if (!id) return;
        reserved.insert(id);
        identified |= primary;
    }
    bool allows(std::uint32_t id, bool equipped) const {
        return identified && !equipped && !reserved.contains(id);
    }
};
}  // namespace lootbeams::deathdrop
