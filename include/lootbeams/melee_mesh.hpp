#pragma once
#include "lootbeams/surface.hpp"
#include <cstring>
#include <string>
#include <string_view>

namespace lootbeams::anchoring {
// A renderer can discard its CPU buffers completely. Use a matching static
// world-model shape from the winning loose/archive resource in that case.
// Keep all offsets inside the resource and inside the selected block.
constexpr std::size_t maxMeshBytes = 4 * 1024 * 1024;
struct MeshIdentity {
    std::string_view name;
    Vec3 center;
    float radius;
    std::uint32_t vertices, triangles;
};
inline std::string meshPath(std::string_view input) {
    if (input.empty() || input.size() > 512 || input.find("..") != input.npos ||
        input.find(':') != input.npos || input.front() == '/' || input.front() == '\\') return {};
    std::string path(input);
    for (auto& c : path) {
        if (c == '/') c = '\\';
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a'-'A'));
    }
    if (!path.ends_with(".nif")) return {};
    if (path.starts_with("data\\")) path.erase(0,5);
    if (!path.starts_with("meshes\\")) path.insert(0,"meshes\\");
    return path;
}
struct MeshReader {
    std::span<const std::uint8_t> data;
    bool ok = true;
    std::span<const std::uint8_t> take(std::size_t n) {
        if (!ok || n > data.size()) { ok = false; return {}; }
        auto part = data.first(n);
        data = data.subspan(n);
        return part;
    }
    template<class T> T get() {
        T value{};
        auto part = take(sizeof(T));
        if (ok) std::memcpy(&value,part.data(),sizeof(T));
        return value;
    }
    std::string_view text(std::size_t n) {
        auto part = take(n);
        if (part.empty()) return {};
        return {reinterpret_cast<const char*>(part.data()),part.size()};
    }
};
inline std::optional<Vec3> meleeSurface(std::span<const Vec3> points,
                                        std::span<const std::uint16_t> indices) {
    auto target = surfaceCentroid(points,indices);
    return target ? surfacePoint(points,indices,*target) : std::nullopt;
}
inline std::optional<Vec3> nifMeleeAnchor(std::span<const std::uint8_t> bytes, const MeshIdentity& live) {
    if (bytes.size() > maxMeshBytes || live.name.empty() || !finite(live.center) ||
        !std::isfinite(live.radius) || live.radius <= 0 || live.radius > 8192 ||
        live.vertices < 3 || live.vertices > 65535 || !live.triangles || live.triangles > 100000) return {};
    MeshReader in{bytes};
    constexpr std::string_view header = "Gamebryo File Format, Version 20.2.0.7\n";
    if (in.text(header.size()) != header || in.get<std::uint32_t>() != 0x14020007 ||
        in.get<std::uint8_t>() != 1 || in.get<std::uint32_t>() != 12) return {};
    auto count = in.get<std::uint32_t>();
    if (!count || count > 4096 || in.get<std::uint32_t>() != 130) return {};
    for (unsigned i=0;i<4;++i) in.take(in.get<std::uint8_t>());
    auto ntypes = in.get<std::uint16_t>();
    if (!ntypes || ntypes > 512) return {};
    std::vector<std::string_view> types(ntypes);
    for (auto& t : types) t = in.text(in.get<std::uint32_t>());
    std::vector<std::uint16_t> type(count);
    std::vector<std::uint32_t> size(count);
    for (auto& k : type) { k = in.get<std::uint16_t>(); if (k >= ntypes) return {}; }
    for (auto& n : size) n = in.get<std::uint32_t>();
    auto strings = in.get<std::uint32_t>();
    if (!strings || strings > 16384) return {};
    in.take(4);
    std::vector<std::string_view> labels(strings);
    for (auto& text : labels) text = in.text(in.get<std::uint32_t>());
    auto groups = in.get<std::uint32_t>();
    if (groups > count) return {};
    in.take(4 * groups);
    std::optional<Vec3> match;
    for (unsigned i=0;i<count;++i) {
        MeshReader shape{in.take(size[i])};
        if (!in.ok) return {};
        auto kind = types[type[i]];
        if (kind != "BSTriShape" && kind != "BSSubIndexTriShape" && kind != "BSMeshLODTriShape") continue;
        auto name = shape.get<std::uint32_t>();
        if (name >= labels.size() || labels[name] != live.name) continue;
        auto extra = shape.get<std::uint32_t>();
        if (extra > count) continue;
        // Extra links, controller, flags, transform, collision link.
        shape.take(4 * extra + 64);
        Vec3 center{shape.get<float>(),shape.get<float>(),shape.get<float>()};
        float radius = shape.get<float>();
        float tolerance = std::max(.05f,live.radius*.002f);
        if (!finite(center) || !std::isfinite(radius) || length(center-live.center)>tolerance ||
            std::abs(radius-live.radius)>tolerance || shape.get<std::int32_t>() != -1) continue;
        shape.take(8);
        auto desc = shape.get<std::uint64_t>();
        const unsigned flags = static_cast<unsigned>(desc >> 44);
        const bool full = (flags & 0x400u) != 0;
        const auto stride = static_cast<unsigned>(desc & 15u)*4u;
        if (!(flags & 1) || (flags & 0x40) || stride < (full ? 12u : 6u)) continue;
        if (shape.get<std::uint32_t>() != live.triangles || shape.get<std::uint16_t>() != live.vertices) continue;
        auto lengthBytes = shape.get<std::uint32_t>();
        if (!shape.ok || lengthBytes != live.vertices*stride + live.triangles*6 ||
            lengthBytes > shape.data.size() || match) return {};
        std::vector<Vec3> positions(live.vertices);
        for (auto& v : positions) {
            MeshReader vertex{shape.take(stride)};
            auto coordinate = [&] { return full ? vertex.get<float>() : halfPosition(vertex.get<std::uint16_t>()); };
            v = {coordinate(),coordinate(),coordinate()};
            if (!vertex.ok || !finite(v) || std::max({std::abs(v.x),std::abs(v.y),std::abs(v.z)})>8192) return {};
        }
        std::vector<std::uint16_t> indices(live.triangles*3);
        auto indexBytes = shape.take(live.triangles*6);
        if (!shape.ok) return {};
        std::memcpy(indices.data(),indexBytes.data(),indexBytes.size());
        match = meleeSurface(positions,indices);
        if (!match || length(*match-live.center)>live.radius*1.25f+1.f) return {};
    }
    return match;
}

// Elapsed delays between attempts. A permanently GPU-only shape stops retrying.
inline constexpr std::array<unsigned,4> meleeRetryMS{125,350,900,2000};
} // namespace lootbeams::anchoring
