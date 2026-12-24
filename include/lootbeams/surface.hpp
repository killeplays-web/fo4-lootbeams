#pragma once
#include "lootbeams/core.hpp"
#include <limits>
namespace lootbeams::anchoring {
inline float dot(Vec3 a, Vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
// Closest point on a nondegenerate triangle, including its edges.
inline Vec3 closestTriangle(Vec3 p, Vec3 a, Vec3 b, Vec3 c) {
    auto ab = b - a, ac = c - a, ap = p - a;
    float d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0 && d2 <= 0) {
        return a;
    }
    auto bp = p - b;
    float d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) {
        return b;
    }
    float vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) {
        return a + ab * (d1 / (d1 - d3));
    }
    auto cp = p - c;
    float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0 && d5 <= d6) {
        return c;
    }
    float vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) {
        return a + ac * (d2 / (d2 - d6));
    }
    float va = d3 * d6 - d5 * d4;
    if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0) {
        return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
    }
    float inv = 1.f / (va + vb + vc);
    return a + ab * (vb * inv) + ac * (vc * inv);
}
// Area-weighted centroid of the actual triangle surface. This remains tied to
// occupied geometry when a mesh's bounding sphere is offset or its shape is concave.
inline std::optional<Vec3> surfaceCentroid(std::span<const Vec3> vertices,
                                           std::span<const std::uint16_t> indices) {
    if (indices.empty() || indices.size() % 3) {
        return {};
    }
    double totalArea = 0.0, sumX = 0.0, sumY = 0.0, sumZ = 0.0;
    for (std::size_t i = 0; i < indices.size(); i += 3) {
        if (indices[i] >= vertices.size() || indices[i + 1] >= vertices.size() ||
            indices[i + 2] >= vertices.size()) {
            return {};
        }
        auto a = vertices[indices[i]], b = vertices[indices[i + 1]], c = vertices[indices[i + 2]];
        if (!finite(a) || !finite(b) || !finite(c)) {
            return {};
        }
        float doubleArea = length(cross(b - a, c - a));
        if (!std::isfinite(doubleArea)) {
            return {};
        }
        if (doubleArea < 1e-5f) {
            continue;
        }
        const double area = 0.5 * static_cast<double>(doubleArea);
        sumX += (static_cast<double>(a.x) + b.x + c.x) * (area / 3.0);
        sumY += (static_cast<double>(a.y) + b.y + c.y) * (area / 3.0);
        sumZ += (static_cast<double>(a.z) + b.z + c.z) * (area / 3.0);
        totalArea += area;
    }
    if (!std::isfinite(totalArea) || totalArea <= 1e-8) {
        return {};
    }
    Vec3 result{static_cast<float>(sumX / totalArea), static_cast<float>(sumY / totalArea),
                static_cast<float>(sumZ / totalArea)};
    return finite(result) ? std::optional<Vec3>(result) : std::nullopt;
}
inline std::optional<Vec3> surfacePoint(std::span<const Vec3> vertices,
                                        std::span<const std::uint16_t> indices, Vec3 target) {
    if (!finite(target) || indices.size() % 3) {
        return {};
    }
    float best = std::numeric_limits<float>::infinity();
    std::optional<Vec3> result;
    for (std::size_t i = 0; i < indices.size(); i += 3) {
        if (indices[i] >= vertices.size() || indices[i + 1] >= vertices.size() ||
            indices[i + 2] >= vertices.size()) {
            return {};
        }
        auto a = vertices[indices[i]], b = vertices[indices[i + 1]], c = vertices[indices[i + 2]];
        if (!finite(a) || !finite(b) || !finite(c) || length(cross(b - a, c - a)) < 1e-5f) {
            continue;
        }
        auto q = closestTriangle(target, a, b, c);
        float d = length(q - target);
        if (finite(q) && std::isfinite(d) && d < best) {
            best = d;
            result = q;
        }
    }
    return result;
}
inline float halfPosition(std::uint16_t h) {
    unsigned exponent = (h >> 10) & 31, m = h & 1023;
    float v = exponent == 31  ? std::numeric_limits<float>::quiet_NaN()
              : exponent == 0 ? std::ldexp(float(m), -24)
                              : std::ldexp(float(1024 + m), int(exponent) - 25);
    return h & 0x8000 ? -v : v;
}
} // namespace lootbeams::anchoring
