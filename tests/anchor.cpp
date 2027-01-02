#include "lootbeams/anchor.hpp"
#include "lootbeams/melee_mesh.hpp"
#include <cstdlib>
#include <iostream>
using namespace lootbeams;
using namespace lootbeams::anchoring;
void check(bool x) {
    if (!x) {
        std::cerr << "anchor check failed\n";
        std::abort();
    }
}
// Minimal stream-130 static shape with a deliberately off-center bound.
std::vector<std::uint8_t> testMesh(bool full, bool skinned, bool badIndex) {
    std::vector<std::uint8_t> bytes;
    auto put = [&](auto value) {
        auto p = reinterpret_cast<const std::uint8_t*>(&value);
        bytes.insert(bytes.end(),p,p+sizeof(value));
    };
    auto text = [&](std::string_view value) {
        bytes.insert(bytes.end(),value.begin(),value.end());
    };
    text("Gamebryo File Format, Version 20.2.0.7\n");
    put(0x14020007u); put(std::uint8_t(1)); put(12u); put(1u); put(130u);
    put(0u); // Four empty export strings.
    put(std::uint16_t(1)); put(10u); text("BSTriShape"); put(std::uint16_t(0));
    auto sizeOffset = bytes.size();
    put(0u); put(1u); put(6u); put(6u); text("Cane:0"); put(0u);
    auto start = bytes.size();
    put(0u); put(1u); put(0u);
    bytes.resize(bytes.size()+64);
    put(0.f); put(0.f); put(0.f); put(12.f); put(skinned ? 1 : -1); put(-1); put(-1);
    put((std::uint64_t(full ? 0x401 : 1)<<44) | (full ? 4u : 2u));
    put(1u); put(std::uint16_t(3)); put(3u*(full ? 16u : 8u)+6u);
    for (unsigned corner=0; corner<3; ++corner) {
        auto x = static_cast<std::uint16_t>(corner == 1 ? 0x4400u : 0x4000u);
        auto y = static_cast<std::uint16_t>(corner == 2 ? 0x4000u : 0);
        if (full) { put(halfPosition(x)); put(halfPosition(y)); put(3.f); put(0.f); }
        else { put(x); put(y); put(std::uint16_t(0x4200)); put(std::uint16_t(0)); }
    }
    put(std::uint16_t(0)); put(std::uint16_t(1)); put(std::uint16_t(badIndex ? 9 : 2));
    auto size = static_cast<std::uint32_t>(bytes.size()-start);
    std::memcpy(bytes.data()+sizeOffset,&size,sizeof(size));
    return bytes;
}
int main() {
    check(meshPath("Weapons/Cane.nif") == "meshes\\weapons\\cane.nif");
    check(meshPath("DATA/Meshes/Test.NIF") == "meshes\\test.nif");
    check(meshPath("../weapons/foo.nif").empty() && meshPath("x.dds").empty());
    for (bool full : {false,true}) {
        const MeshIdentity live{"Cane:0",{0,0,0},12,3,1};
        const auto bytes = testMesh(full,false,false);
        auto point = nifMeleeAnchor(bytes,live);
        check(point && length(*point-Vec3{8.f/3,2.f/3,3.f})<.001f);
        auto wrong = live;
        wrong.name = "Cane:1";
        check(!nifMeleeAnchor(bytes,wrong));
        wrong = live; wrong.radius = 18;
        check(!nifMeleeAnchor(bytes,wrong));
        wrong = live; wrong.triangles = 2;
        check(!nifMeleeAnchor(bytes,wrong));
        check(!nifMeleeAnchor(testMesh(full,true,false),live));
        check(!nifMeleeAnchor(testMesh(full,false,true),live));
        for (std::size_t cut=0; cut<bytes.size(); ++cut)
            check(!nifMeleeAnchor(std::span(bytes).first(cut),live));
    }
    std::vector<Shape> rifle = {{{-24, 0, 0}, 24, "Stock", "", false},
                                {{0, 0, 0}, 12, "Receiver:0", "", false},
                                {{42, 0, 0}, 42, "BarrelLong", "", false},
                                {{0, 0, 10}, 6, "Scope", "", false}};
    check(choose(rifle) == 1);
    rifle[1].name = "shape0";
    rifle[1].parent = "Receiver";
    check(choose(rifle) == 1);
    rifle.push_back({{1, 2, 3}, 0, "LootBeamAnchor", "", true});
    check(choose(rifle) == 4);
    std::vector<Shape> heavy = {{{0, 0, 0}, 35, "Housing", "", false},
                                {{80, 0, 0}, 75, "Barrel", "", false},
                                {{-20, 0, 0}, 25, "AmmoBelt", "", false}};
    check(choose(heavy) == 0);
    std::vector<Shape> grenade = {{{0, 0, 0}, 5, "GrenadeBody", "", false},
                                  {{0, 0, 5}, 1, "Handle", "", false}};
    check(choose(grenade) == 0);
    std::vector<Shape> generic = {{{0, 0, 0}, 15, "Mesh001", "", false},
                                  {{60, 0, 0}, 4, "Mesh002", "", false}};
    check(choose(generic) == 0);
    check(!choose(std::vector<Shape>{{{0, 0, 0}, 0, "", "", false}}));
    check(!choose(std::vector<Shape>{}));
    check(explicitName("LB_Anchor"));
    check(!explicitName("ReceiverAnchor"));
    check(semantic("ReceiverScope") == -.8f);

    // Recorded BaseballBat:0 bound and attachment names. Keep the chosen
    // local center through live and deferred mesh availability.
    const Shape bat{{-.02f, 19.62f, 0.f}, 27.86f, "BaseballBat:0", "BaseballBat", false};
    std::vector<Shape> batParts{bat, {{0, 38, 0}, 6, "Spike:0", "BaseballBat", false}};
    check(choose(batParts, true) == 0);
    check(useBatCenter(bat, true));
    check(!useBatCenter(bat, false));
    check(!useBatCenter(batParts[1], true));
    auto variant = bat;
    variant.name = "Baseball_Bat";
    check(useBatCenter(variant, true));
    variant.name = "BaseballBatGrip:0";
    check(!useBatCenter(variant, true));
    variant.name = "WalkingCane:0";
    check(!useBatCenter(variant, true));
    batParts.push_back({{}, 0, "LootBeamAnchor", "BaseballBat", true});
    check(choose(batParts, true) == 2);
    check(!useBatCenter(batParts[2], true));

    // A tire-iron-style melee mesh can name its main shaft "Handle". That
    // name must not be penalized like a firearm grip, while collision geometry
    // remains excluded.
    std::vector<Shape> tireIron = {{{-28, 0, 0}, 18, "Head", "TireIron", false},
                                   {{12, 0, 0}, 62, "Handle", "TireIron", false},
                                   {{40, 0, 0}, 8, "Collision", "TireIron", false}};
    check(semantic("Handle", true) == 1.f);
    check(semantic("Handle", false) == -.8f);
    check(semantic("TireIron", true) == 1.f);
    check(semantic("Collision", true) == -.8f);
    check(excluded("Collision:0"));
    check(excluded("bhkCollision"));
    check(!excluded("WalkingCane:0"));
    check(semantic("WalkingCane:0", true) == 1.f);
    check(semantic("KatanaBlade:0", true) == 1.f);
    check(choose(tireIron, true) == 1);
    std::vector<Shape> cane{{{0, 0, 0}, 32, "WalkingCane:0", "", false},
                             {{0, 0, 0}, 80, "Collision:0", "", false}};
    check(choose(cane, true) == 0);

    // Concave L-shaped surface: its area centroid sits in empty space. The
    // projected anchor must land on one of the actual inner edges, not hover
    // at the centroid or use an offset bounding-sphere center.
    std::vector<Vec3> lVerts{{0, 0, 0}, {8, 0, 0}, {8, 2, 0},
                             {0, 2, 0}, {2, 2, 0}, {2, 8, 0}, {0, 8, 0}};
    // Two rectangles triangulated independently so the empty quadrant is not
    // accidentally filled by a fan across the concave corner.
    std::vector<std::uint16_t> lIds{0, 1, 2, 0, 2, 3, 3, 4, 5, 3, 5, 6};
    auto centroid = surfaceCentroid(lVerts, lIds);
    check(centroid && std::abs(centroid->x - 19.f / 7.f) < .001f &&
          std::abs(centroid->y - 19.f / 7.f) < .001f);
    auto surfaceAnchor = surfacePoint(lVerts, lIds, *centroid);
    check(surfaceAnchor.has_value());
    bool onInnerVertical = std::abs(surfaceAnchor->x - 2.f) < .001f &&
                           surfaceAnchor->y >= 2.f && surfaceAnchor->y <= 8.f;
    bool onInnerHorizontal = std::abs(surfaceAnchor->y - 2.f) < .001f &&
                             surfaceAnchor->x >= 2.f && surfaceAnchor->x <= 8.f;
    check(onInnerVertical || onInnerHorizontal);

    auto expected = choose(heavy);
    for (int i = 0; i < 360; ++i) {
        float a = i * 3.14159265358979323846f / 180.f;
        auto rotated = heavy;
        for (auto& s : rotated) {
            auto p = s.center;
            s.center = {p.x * std::cos(a) - p.y * std::sin(a) + 100,
                        p.x * std::sin(a) + p.y * std::cos(a) - 50, p.z + 22};
        }
        check(choose(rotated) == expected);
    }
    std::vector<Vec3> verts{{0, 0, 0}, {10, 0, 0}, {0, 10, 0}, {0, 0, 0}};
    std::vector<std::uint16_t> ids{0, 1, 2};
    auto p = surfacePoint(verts, ids, {3, 3, 5});
    check(p && length(*p - Vec3{3, 3, 0}) < .001f);
    p = surfacePoint(verts, ids, {8, 8, 2});
    check(p && length(*p - Vec3{5, 5, 0}) < .001f);
    ids = {0, 1, 9};
    check(!surfacePoint(verts, ids, {0, 0, 0}));
    ids = {0, 3, 0};
    check(!surfacePoint(verts, ids, {0, 0, 0}));
    check(halfPosition(0x3c00) == 1.f && halfPosition(0xc000) == -2.f && halfPosition(0x0001) > 0.f);
    std::cout << "Anchor tests passed\n";
}
