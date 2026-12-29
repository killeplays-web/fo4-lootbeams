#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
namespace lootbeams::launch {
struct Vector {
    float x, y, z;
};
inline float magnitude(Vector v) {
    return std::hypot(v.x, v.y, v.z);
}
inline bool finite(Vector v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
struct Plan {
    Vector impulse, delta;
};
// Havok metres/second. Strength is a bounded velocity increment, converted
// to a physical impulse using the actual inverse mass, not WEAP weight.
inline std::optional<Plan> plan(Vector before, float inverseMass, float x, float y, unsigned strength, bool fountain = false) {
    if (!strength || !finite(before) || !std::isfinite(inverseMass) || inverseMass < .001f ||
        inverseMass > 1000.f || !std::isfinite(x) || !std::isfinite(y) || magnitude(before) > 4.f) {
        return {};
    }
    // Midget rewards have their own bounded arc. Keep regular enemy drops unchanged.
    const float speed = fountain ? std::min(5.6f, float(strength) * .55f)
                                 : std::min(strength, 20u) * .125f;
    const float limit = fountain ? 6.f : 2.5f;
    float radial = std::hypot(x, y);
    if (radial > .24f) {
        x *= .24f / radial;
        y *= .24f / radial;
    }
    Vector delta{x * speed, y * speed, std::max(0.f, speed * .94f - before.z)};
    float n = magnitude(delta);
    if (n > limit) {
        delta.x *= limit / n;
        delta.y *= limit / n;
        delta.z *= limit / n;
    }
    if (magnitude({before.x + delta.x, before.y + delta.y, before.z + delta.z}) > (fountain ? 6.f : 4.f) ||
        magnitude(delta) < .001f) {
        return {};
    }
    Vector impulse{delta.x / inverseMass, delta.y / inverseMass, delta.z / inverseMass};
    if (!finite(impulse) || magnitude(impulse) > 250.f) {
        return {};
    }
    return Plan{impulse, delta};
}
} // namespace lootbeams::launch
