#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <unordered_set>

namespace lootbeams::encounter {
using ID = std::uint32_t;
constexpr float prepareRange = 600;
// Search several compact rings around the loot source instead of retrying the
// same six positions twice. Normal and test spawns share these safe probes.
constexpr unsigned maxPrepared = 2, attempts = 80;
constexpr unsigned probesPerFrame = 6;
// A failed placement remains one plan, no matter how many points are sampled.
// Stop after a successful probe or a frame budget, whichever comes first.
template<class Probe, class Expired>
auto searchBatch(unsigned& next, Probe probe, Expired expired) -> decltype(probe(0u)) {
    for (unsigned n = 0; n < probesPerFrame && next < attempts; ++n) {
        if (auto spot = probe(next++)) return spot;
        if (expired()) break;
    }
    return {};
}

enum class Trigger { quickLoot, lockChanged };
constexpr bool eligible(Trigger trigger, bool locked, bool hasLock) {
    return !locked && (trigger == Trigger::quickLoot || hasLock);
}

// One-shot guaranteed rolls requested by the MCM test button. Requests are
// consumed only when an eligible, unused container actually gets a roll.
struct TestRollQueue {
    unsigned count{};
    constexpr bool enqueue(unsigned limit = 8) {
        if (!limit || count >= limit) return false;
        ++count;
        return true;
    }
    constexpr bool pending() const { return count != 0; }
    constexpr unsigned chance(unsigned configured) const {
        return pending() ? 100u : configured;
    }
    constexpr bool consume() {
        if (!pending()) return false;
        --count;
        return true;
    }
    constexpr void clear() { count = 0; }
};

// A HUD refresh can repeat the same handle. Only the first unlocked
// state on a new target is an opening. An empty or locked panel rearms it.
constexpr bool hudOpened(ID previous, ID current) {
    return current && previous != current;
}

// OPEN remains compatible with the original co-save. A stored roll belongs to
// an untouched container. Preserve both outcomes, even when leaving the cell.
enum class Outcome { ignored, miss, won, retry };
struct Ledger {
    std::unordered_set<ID> opened;
    std::unordered_map<ID, bool> rolls;
    // One outstanding retry, either waiting or attached to a specific plan/actor.
    // Only a waiting retry replaces a draw. Concurrent failures coalesce even
    // while the retry is being placed or its new actor is being verified.
    bool waiting = false;
    ID retryOwner = 0;
    std::unordered_set<ID> planned;

    template<class Roll>
    Outcome start(ID id, unsigned chance, Roll random) {
        if (!id || !chance || opened.contains(id) || planned.contains(id)) return Outcome::ignored;
        if (waiting) {
            waiting = false;
            retryOwner = id;
            rolls.erase(id);
            opened.insert(id);
            planned.insert(id);
            return Outcome::retry;
        }
        if (!consume(id, chance, random)) return Outcome::miss;
        planned.insert(id);
        return Outcome::won;
    }
    void placed(ID source, ID actor) {
        planned.erase(source);
        if (retryOwner == source) retryOwner = actor;
    }
    void finish(ID owner, bool success) {
        planned.erase(owner);
        if (retryOwner == owner) retryOwner = 0;
        if (!success && !retryOwner) waiting = true;
    }
    // No scene pointers or unplaced plans survive a save. A placed retry is
    // resumed via PEND, never concurrently reissued as a new encounter.
    ID savedRetry() const {
        if (retryOwner && !planned.contains(retryOwner)) return retryOwner;
        return waiting || !planned.empty() ? 1u : 0u;
    }
    void restoreRetry(ID token, bool hasPendingActor) {
        retryOwner = token >= 0xFF000000 && hasPendingActor ? token : 0;
        waiting = token && !retryOwner;
    }
    bool reset(ID id) {
        auto consumed = opened.erase(id);
        auto prepared = rolls.erase(id);
        return consumed || prepared;
    }
    template<class Roll>
    bool prepare(ID id, unsigned chance, Roll random) {
        if (!id || !chance || opened.contains(id)) return false;
        if (auto i = rolls.find(id); i != rolls.end()) return i->second;
        return rolls.emplace(id, random(chance)).first->second;
    }
    template<class Roll>
    bool consume(ID id, unsigned chance, Roll random) {
        if (!id || !chance || opened.contains(id)) return false;
        bool won = prepare(id, chance, random);
        rolls.erase(id);
        opened.insert(id);
        return won;
    }
};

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

struct Point { float x, y, z; };
inline bool finite(Point p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}
inline float range(Point a, Point b) {
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
}
inline Point candidate(Point box, Point player, unsigned n) {
    // Search the player-facing gap first, then sweep the sides and back of the
    // source. Five rings keep every candidate close to the loot source while
    // giving cluttered rooms substantially more than six unique positions.
    constexpr float offsets[] = {
        0.f, -.39269908f, .39269908f, -.78539816f, .78539816f,
        -1.17809725f, 1.17809725f, -1.57079633f, 1.57079633f,
        -1.96349541f, 1.96349541f, -2.35619449f, 2.35619449f,
        -2.74889357f, 2.74889357f, 3.14159265f
    };
    constexpr float radii[] = {96.f, 144.f, 192.f, 240.f, 288.f};
    const float heading = std::atan2(player.y - box.y, player.x - box.x);
    constexpr unsigned directions = 16;
    // At QuickLoot distance the near arc often intersects the player or lies
    // behind the camera. Check the flanks first without losing any location.
    constexpr unsigned flankFirst[] = {9,10,11,12,7,8,13,14,5,6,15,3,4,1,2,0};
    const unsigned index = n % directions;
    const float distance = std::hypot(player.y - box.y, player.x - box.x);
    const float angle = heading + offsets[distance < 176.f ? flankFirst[index] : index];
    const float radius = radii[std::min(n / directions, 4u)];
    return {box.x + radius * std::cos(angle), box.y + radius * std::sin(angle), box.z};
}

// Sample full-size actor clearance before enabling a reference. Do not rely
// on the smaller final scale. Ground queries return world Z or no safe hit.
template<class Floor, class Clear, class Free>
std::optional<Point> validate(Point p, Point box, Point player,
                              Floor floor, Clear clear, Free vacant) {
    if (!finite(p) || !finite(box) || !finite(player)) return {};
    const float radius = std::hypot(p.x - box.x, p.y - box.y);
    if (radius < 80 || radius > 300) return {};
    // Wall safes and boxes on shelves can have pivots well above the floor.
    // Probe at foot height and still require a continuous walkable route.
    const float z = player.z;
    auto hit = floor(Point{p.x,p.y,z + 40}, Point{p.x,p.y,z - 36.f});
    if (!hit || !std::isfinite(*hit) || std::abs(*hit - z) > 28) return {};
    p.z = *hit;
    if (std::abs(p.z - box.z) > 320 || !vacant(p)) return {};
    const float d = std::hypot(player.x - p.x, player.y - p.y);
    if (d < 72 || d > 400) return {};
    // Check center, four sides and four corners at full-size NPC scale.
    constexpr std::array<Point,9> footprint{{{0,0,0},{24,0,0},{-24,0,0},{0,24,0},{0,-24,0},
                                              {18,18,0},{18,-18,0},{-18,18,0},{-18,-18,0}}};
    for (auto v : footprint) {
        const float x = p.x + v.x, y = p.y + v.y;
        if (v.x || v.y) {
            auto support = floor(Point{x,y,p.z+14}, Point{x,y,p.z-14});
            if (!support || !std::isfinite(*support) || std::abs(*support - p.z) > 10) return {};
        }
        if (!clear(Point{x,y,p.z+12}, Point{x,y,p.z+152})) return {};
    }
    // Horizontal clearance at low, torso and head height prevents a
    // valid foot point from putting the full-size actor through nearby props.
    for (float h : {30.f, 88.f, 140.f}) {
        if (!clear(Point{p.x-32,p.y,p.z+h}, Point{p.x+32,p.y,p.z+h}) ||
            !clear(Point{p.x,p.y-32,p.z+h}, Point{p.x,p.y+32,p.z+h})) return {};
    }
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
    p.z += 4;
    return p;
}

// NiMatrix3 uses columns. Halo cards are XY, motes XZ. Use pitch as well
// as yaw so the cards do not become edge-on while looking down at a box.
struct Billboard { Point right, up, toward; };
inline Billboard billboard(Point delta) {
    const float xy = std::hypot(delta.x,delta.y);
    const float d = std::hypot(xy,delta.z);
    const float c = xy > .001f ? delta.x/xy : 1.f;
    const float s = xy > .001f ? delta.y/xy : 0.f;
    const float h = d > .001f ? xy/d : 1.f;
    const float v = d > .001f ? delta.z/d : 0.f;
    return {{s,-c,0}, {-c*v,-s*v,h}, {c*h,s*h,v}};
}
// Friendly hubs that do not consistently carry LocTypeSettlement.
constexpr bool friendlyHub(std::uint32_t id) {
    switch (id) {
    case 0x2CEF:  // Diamond City
    case 0x22610: // Goodneighbor
    case 0x2BE8D: // Vault 81
    case 0x482C2: // Railroad HQ
    case 0x681AC: // Institute
    case 0x4852B: // Atom Cats garage
    case 0xED94E: // Drumlin Diner
        return true;
    default: return false;
    }
}
constexpr float burstBodyScale(unsigned percent) {
    return float(std::clamp(percent, 20u, 100u)) * .01f;
}
// The duration slider controls the whole animation. Keep a visible footprint
// on very small actors without lifting the center above their head.
constexpr float burstDuration = 1.f;
constexpr float burstFootprint(float body) { return std::clamp(body,.6f,1.f); }
constexpr float burstDepth(float body, float distance) {
    return std::min(33.f*burstFootprint(body),std::max(0.f,distance-24.f));
}
struct Spark { Point offset; float scale; };
inline Spark spark(unsigned i, float age) {
    const float t = std::clamp(age / burstDuration, 0.f, 1.f);
    // Two alternating rings. Half of the motes relaunch at midlife, while
    // the others continue their original arcs. No additional scene nodes.
    const float phase = (i%2 && t >= .5f) ? (t-.5f)*2.f : t;
    const float a = i*2.39996323f + phase*.42f;
    const float r = 28.f + (19.f + (i*13)%28)*phase;
    const float lift = (42.f+(i*19)%35)*phase-56.f*phase*phase;
    const float fade = std::clamp((1.f-t)*4.f,0.f,1.f);
    return {{r*std::cos(a), r*std::sin(a)*.8f+lift, 0}, (13.f+i%6)*fade};
}
} // namespace lootbeams::encounter
