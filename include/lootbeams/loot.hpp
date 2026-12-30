#pragma once
#include "core.hpp"
#include "settings.hpp"
#include <charconv>
#include <string_view>
namespace lootbeams::loot {
struct Block {
    std::string plugin;
    std::uint32_t id;
};
inline std::optional<Block> parse(std::string token) {
    auto separator = token.find('|');
    auto name = separator == std::string::npos ? std::string{} : settings::trim(token.substr(0, separator));
    if (separator != std::string::npos && name.empty()) {
        return {};
    }
    auto digits = settings::trim(separator == std::string::npos ? token : token.substr(separator + 1));
    if (digits.starts_with("0x") || digits.starts_with("0X")) {
        digits.erase(0, 2);
    }
    if (digits.empty() || digits.size() > 8) {
        return {};
    }
    std::uint32_t id = 0;
    auto end = digits.data() + digits.size();
    auto r = std::from_chars(digits.data(), end, id, 16);
    if (r.ec != std::errc{} || r.ptr != end || !id || (!name.empty() && id > 0xFFFFFF)) {
        return {};
    }
    return Block{name, id};
}
inline Rating byValue(unsigned value, bool legendary) {
    auto tier = legendary       ? Tier::legendary
                : value >= 1000 ? Tier::epic
                : value >= 250  ? Tier::rare
                : value >= 50   ? Tier::uncommon
                                : Tier::common;
    return {tier, unit(value / 1000.f), .25f};
}
// World drops and inventory rows use the stronger of value and protection.
// Preserve the separate byValue bands used for random reward generation.
inline Rating apparel(unsigned value, float protection, bool legendary) {
    auto rating = byValue(value,legendary);
    if (legendary) return rating;
    if (!std::isfinite(protection)) protection = 0;
    if (protection >= 50 || value >= 1000) rating.tier = Tier::epic;
    else if (protection >= 20 || value >= 250) rating.tier = Tier::rare;
    else if (protection >= 5 || value >= 25) rating.tier = Tier::uncommon;
    return rating;
}
struct RollThresholds {
    unsigned seraph = 25, pearl = 50;
    Rating promote(Rating rating, float base, float current) const {
        if (rating.tier != Tier::legendary || !std::isfinite(base) || !std::isfinite(current) ||
            base <= 0 || current <= base) {
            return rating;
        }
        const double gain = (double(current) - base) * 100;
        if (gain >= double(base) * std::max(seraph + 1, pearl)) {
            rating.tier = Tier::pearlescent;
        } else if (gain >= double(base) * seraph) {
            rating.tier = Tier::seraph;
        }
        return rating;
    }
};
inline bool allowed(Tier tier, unsigned minimum, bool onlyLegendary) {
    return static_cast<unsigned>(tier) >= minimum && (!onlyLegendary || legendaryTier(tier));
}
} // namespace lootbeams::loot
