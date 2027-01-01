#pragma once
#include "lootbeams/core.hpp"
#include <string>
#include <string_view>
#include <cctype>
#include <limits>
namespace lootbeams::anchoring {
struct Shape {
    Vec3 center{};
    float radius{};
    std::string name, parent;
    bool explicitAnchor = false;
};
inline std::string normalized(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        if (std::isalnum(c)) {
            out.push_back(static_cast<char>(std::tolower(c)));
        }
    }
    return out;
}
inline bool explicitName(std::string_view s) {
    auto n = normalized(s);
    return n == "lootanchor" || n == "lootbeamanchor" || n == "lbanchor";
}
// A round bat has a solid midpoint. Projecting onto the nearest triangle
// moves the beam to one side, and the wider barrel biases the surface centroid.
// Match the body shape itself so attachments and explicit markers stay independent.
inline bool useBatCenter(const Shape& shape, bool melee) {
    if (!melee || shape.explicitAnchor) return false;
    const auto name = normalized(shape.name);
    return name == "baseballbat" || name == "baseballbat0";
}
// Collision proxies and transient geometry must never become anchors, even if
// their bounds happen to contain the center of the visible weapon.
inline bool excluded(std::string_view s) {
    auto n = normalized(s);
    for (auto t : {"collision", "havok", "hitbox", "muzzleflash", "projectile",
                   "particle", "effect", "decal"}) {
        if (n.find(t) != std::string::npos) return true;
    }
    return false;
}
inline float semantic(std::string_view s, bool melee = false) {
    auto n = normalized(s);
    auto has = [&](std::string_view t) { return n.find(t) != std::string::npos; };

    // Collision and transient effect meshes are never useful beam anchors.
    // Firearm attachment names are also noise on melee models when present.
    for (auto t : {"collision", "havok", "muzzleflash", "projectile", "particle", "effect", "decal",
                   "glass", "lens", "scope", "sight", "suppressor", "silencer", "muzzle", "barrel",
                   "stock", "magazine", "ammo", "cartridge", "belt", "trigger", "bipod"}) {
        if (has(t)) {
            return -.8f;
        }
    }
    if (melee) {
        // In melee NIFs, these names commonly identify the actual weapon body,
        // not optional firearm accessories. Include thin weapons whose only
        // visible shape is named after the weapon (for example WalkingCane:0).
        for (auto t : {"tireiron", "tirewrench", "wrench", "crowbar", "melee", "weapon", "handle",
                       "grip", "haft", "shaft", "head", "blade", "hammer", "hook", "spike", "claw",
                       "club", "bat", "axe", "mace", "sword", "staff", "spear", "pipe", "rod", "body",
                       "cane", "walkingstick", "knife", "dagger", "machete", "katana", "sickle",
                       "cleaver", "saber", "rapier", "cutlass", "shiv", "bayonet"}) {
            if (has(t)) {
                return 1.f;
            }
        }
        return 0.f;
    }
    for (auto t : {"grip", "handle"}) {
        if (has(t)) {
            return -.8f;
        }
    }
    for (auto t : {"receiver", "mainbody", "weaponbody", "housing", "chassis", "frame", "grenadebody",
                   "shell", "body"}) {
        if (has(t)) {
            return 1.f;
        }
    }
    return 0.f;
}
inline std::optional<std::size_t> choose(std::span<const Shape> shapes, bool melee = false) {
    Vec3 center{};
    float weight = 0.f, largest = 0.f;
    for (auto& s : shapes) {
        if (!finite(s.center) || excluded(s.name) || excluded(s.parent)) {
            continue;
        }
        if (s.explicitAnchor) {
            return static_cast<std::size_t>(&s - shapes.data());
        }
        if (!std::isfinite(s.radius) || s.radius <= .01f || s.radius > 1024.f) {
            continue;
        }
        float w = s.radius * s.radius;
        center = center + s.center * w;
        weight += w;
        largest = std::max(largest, s.radius);
    }
    if (weight <= 0 || !std::isfinite(weight) || largest <= 0) {
        return {};
    }
    center = center * (1.f / weight);
    float best = -std::numeric_limits<float>::infinity();
    std::optional<std::size_t> result;
    for (std::size_t i = 0; i < shapes.size(); ++i) {
        auto& s = shapes[i];
        if (!finite(s.center) || excluded(s.name) || excluded(s.parent) ||
            !std::isfinite(s.radius) || s.radius <= .01f || s.radius > 1024.f) {
            continue;
        }
        float meaning = semantic(s.name, melee);
        if (meaning == 0.f) {
            meaning = semantic(s.parent, melee) * .75f;
        }
        float central = 1.f / (1.f + length(s.center - center) / largest);
        float size = std::sqrt(s.radius / largest);
        float score = .55f * meaning + .28f * central + .17f * size;
        if (score > best) {
            best = score;
            result = i;
        }
    }
    return result;
}
} // namespace lootbeams::anchoring
