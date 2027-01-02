#include "lootbeams/launch.hpp"
#include <cstdlib>
#include <iostream>
using namespace lootbeams::launch;
void check(bool v) {
    if (!v) {
        std::abort();
    }
}
int main() {
    auto p = plan({0, 0, 0}, .5f, .24f, 0, 8);
    check(p.has_value() && p->delta.z > .9f && p->delta.z < 1.f);
    auto heavy = plan({0, 0, 0}, .1f, .24f, 0, 8);
    check(heavy && std::abs(heavy->delta.z - p->delta.z) < .001f && heavy->impulse.z > p->impulse.z);
    auto falling = plan({0, 0, -1}, 1, 0, 0, 8);
    check(falling && falling->delta.z > 1.f);
    check(!plan({0, 0, 5}, 1, 0, 0, 8));
    check(!plan({0, 0, 0}, 0, 0, 0, 8));
    check(!plan({0, 0, 0}, 1, 0, 0, 0));
    auto capped = plan({0, 0, 0}, 1, 1, 1, 100);
    check(capped && magnitude(capped->delta) <= 2.501f);
    check(!plan({NAN, 0, 0}, 1, 0, 0, 8));
    auto fountain = plan({0,0,-.25f},.04f,.24f,0,8,true);
    check(fountain && fountain->delta.z - .25f > 4.f && fountain->delta.x > .95f);
    auto maximum = plan({0,0,0},1.f,.5f,0,20,true);
    check(maximum && magnitude(maximum->delta) <= 6.f);
    check(!plan({0,0,0},1.f,0,0,0,true));
    check(!plan({0,0,0},.001f,0,0,8,true));
    std::cout << "Launch planning tests passed\n";
}
