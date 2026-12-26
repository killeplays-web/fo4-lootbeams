#include "lootbeams/death_guard.hpp"
#include <cstdlib>
using lootbeams::deathdrop::DeathGuard;
void check(bool ok) { if (!ok) std::abort(); }
int main() {
    DeathGuard guard;
    check(!guard.allows(1, false));  // no positive identification
    guard.remember(3, false);        // grenade alone is insufficient
    check(!guard.allows(1, false));
    guard.remember(1, true);
    check(!guard.allows(1, true));
    check(!guard.allows(1, false));  // cleared flag or ambiguous second stack
    check(!guard.allows(3, false));
    check(guard.allows(2, false));   // spare
    check(!guard.allows(2, true));   // equipped after snapshot
    auto pending = guard;
    pending.remember(2, true);
    check(!pending.allows(1, false) && !pending.allows(2, false));
    check(pending.allows(4, false));
}
