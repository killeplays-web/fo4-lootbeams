#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstddef>
#include <optional>
#include <vector>
#include <utility>

namespace lootbeams::encounter {
using ID = std::uint32_t;
constexpr float rollRange = 3000, planRange = 1500, prepareRange = 600;
constexpr float groupRadius = 560.f;
constexpr std::size_t maxRememberedActors = 65536;
constexpr unsigned maxPrepared = 2, attempts = 12;
struct Point { float x, y, z; };
struct Member { ID id; unsigned category; std::uint32_t family; Point position; };

// A controller can exist several frames before the body is attached.
constexpr float spawnTimeout = 15.f;
struct SpawnStability {
    std::uintptr_t root = 0, controller = 0;
    float stable = 0;
    bool bind(std::uintptr_t model, std::uintptr_t physics) {
        if (root == model && controller == physics) return false;
        root = model;
        controller = physics;
        stable = 0;
        return true;
    }
    void sample(bool visibleAndHostile, float dt) {
        stable = visibleAndHostile && root && controller ? stable + std::clamp(dt,0.f,.05f) : 0.f;
    }
};
enum class SpawnCheck { wait, publish, noBody, notHostile };
constexpr SpawnCheck checkSpawn(bool body, bool hostile, float stable, float age) {
    if (body && hostile && stable >= .10f) return SpawnCheck::publish;
    if (age < spawnTimeout) return SpawnCheck::wait;
    return body && !hostile ? SpawnCheck::notHostile : SpawnCheck::noBody;
}

inline bool finite(Point p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}
inline float range(Point a, Point b) {
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
}
// Connected components of same-category hostiles. One roll is shared by each
// group, rather than rolling separately for every member of a patrol.
inline std::vector<std::vector<std::size_t>> clusterMembers(
    const std::vector<Member>& members, float radius = groupRadius) {
    std::vector<std::vector<std::size_t>> result;
    if (members.empty() || !std::isfinite(radius) || radius <= 0.f) return result;
    std::vector<bool> visited(members.size(), false);
    const float radiusSquared = radius * radius;
    for (std::size_t seed = 0; seed < members.size(); ++seed) {
        if (visited[seed] || !members[seed].id || !finite(members[seed].position)) continue;
        std::vector<std::size_t> group{seed};
        visited[seed] = true;
        for (std::size_t cursor = 0; cursor < group.size(); ++cursor) {
            const auto current = group[cursor];
            for (std::size_t candidate = 0; candidate < members.size(); ++candidate) {
                if (visited[candidate] || members[candidate].category != members[current].category ||
                    members[candidate].family != members[current].family || !members[candidate].id || !finite(members[candidate].position)) continue;
                const auto a = members[current].position, b = members[candidate].position;
                const float dx = a.x-b.x, dy = a.y-b.y, dz = a.z-b.z;
                if (dx*dx + dy*dy + dz*dz <= radiusSquared) {
                    visited[candidate] = true;
                    group.push_back(candidate);
                }
            }
        }
        result.push_back(std::move(group));
    }
    return result;
}
inline Point candidate(Point anchor, Point player, unsigned n) {
    // Place the extra actor clear of the encounter, favoring the player's side.
    constexpr float offsets[] = {0, .91f, -.91f, 1.57f, -1.57f, 3.14159265f};
    float heading = std::atan2(player.y - anchor.y, player.x - anchor.x) + offsets[n % 6];
    const float radius = n < 6 ? 168.f : 240.f;
    return {anchor.x + radius * std::cos(heading), anchor.y + radius * std::sin(heading), anchor.z};
}

// Sample full-size actor clearance before enabling a reference. Do not rely
// on the smaller final scale. Ground queries return world Z or no safe hit.
template<class Floor, class Clear, class Free>
std::optional<Point> validate(Point p, Point box, Point player, bool final,
                              Floor floor, Clear clear, Free vacant) {
    if (!finite(p) || !finite(box) || !finite(player)) return {};
    const float radius = std::hypot(p.x - box.x, p.y - box.y);
    if (radius < 140 || radius > 260) return {};
    const float z = box.z;
    auto hit = floor(Point{p.x,p.y,z + 40}, Point{p.x,p.y,z - (final ? 36.f : 112.f)});
    if (!hit || !std::isfinite(*hit) || (final && std::abs(*hit - box.z) > 28)) return {};
    p.z = *hit;
    if (std::abs(p.z - box.z) > 112 || !vacant(p)) return {};
    const float d = std::hypot(player.x - p.x, player.y - p.y);
    if (d < 72 || (final && d > 600)) return {};
    constexpr std::array<Point,5> footprint{{{0,0,0},{24,0,0},{-24,0,0},{0,24,0},{0,-24,0}}};
    for (auto v : footprint) {
        const float x = p.x + v.x, y = p.y + v.y;
        if (v.x || v.y) {
            auto support = floor(Point{x,y,p.z+14}, Point{x,y,p.z-14});
            if (!support || !std::isfinite(*support) || std::abs(*support - p.z) > 10) return {};
        }
        if (!clear(Point{x,y,p.z+12}, Point{x,y,p.z+152})) return {};
    }
    for (float h : {30.f, 88.f}) {
        if (!clear(Point{p.x-28,p.y,p.z+h}, Point{p.x+28,p.y,p.z+h}) ||
            !clear(Point{p.x,p.y-28,p.z+h}, Point{p.x,p.y+28,p.z+h})) return {};
    }
    if (final) {
        // Reject points across a partition, a drop or a break in a walkway.
        const int steps = static_cast<int>(std::ceil(d / 40.f));
        float prev = p.z;
        for (int i = 1; i < steps; ++i) {
            const float t = static_cast<float>(i) / steps;
            const float x = p.x + (player.x-p.x)*t, y = p.y + (player.y-p.y)*t;
            const float z0 = p.z + (player.z-p.z)*t;
            auto next = floor(Point{x,y,z0+22}, Point{x,y,z0-22});
            if (!next || !std::isfinite(*next) || std::abs(*next - prev) > 18) return {};
            prev = *next;
        }
        if (std::abs(prev-player.z) > 18) return {};
        float t = 1.f - 30.f / d;
        for (float h : {34.f, 96.f}) {
            if (!clear(Point{p.x,p.y,p.z+h}, Point{p.x+(player.x-p.x)*t,
                       p.y+(player.y-p.y)*t,p.z+(player.z-p.z)*t+h})) return {};
        }
    }
    p.z += 4;
    return p;
}

struct Spark { Point offset; float scale; };
inline Spark spark(unsigned i, float age) {
    const float t = std::clamp(age / .8f, 0.f, 1.f);
    const float a = i * 2.39996323f;
    const float r = 3.f + (24 + (i*13)%37)*t*(1.65f-.65f*t);
    float h = 8.f + (i%5)*3 + (50+(i*19)%63)*t - 60*t*t;
    return {{r*std::cos(a), r*std::sin(a), std::max(2.f,h)}, (3.5f+i%4)*(1-t)};
}
} // namespace lootbeams::encounter
