#include "lootbeams/anchor.hpp"
#include "lootbeams/surface.hpp"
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
int main() {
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
