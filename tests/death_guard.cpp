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

    using namespace lootbeams::deathdrop;
    const Identity gun{{5, 7}, 100, 1, false};
    const Identity legendary{{5, 7, 11}, 100, 2, false};
    const Identity other{{5, 7}, 100, 3, false};
    const Identity quest{{5, 7}, 100, 4, true};
    for (unsigned n = 1; n <= 64; ++n) {
        LiveHand live{1, {{gun, n, true}}};
        for (bool equipped : {false, true}) {
            auto plan = live.reconcile({{gun, n, equipped}});
            check(plan && plan->keep && plan->available(plan->expected.front()) == n - 1);
            check(!plan->consume(gun, n));
            if (n > 1) check(plan->consume(gun, n - 1));
            check(plan->matches({{gun, 1, equipped}}));
            check(plan->available(plan->expected.front()) == 0);
            check(!plan->consume(gun, 1));
        }
        Stacks after;
        if (n > 1) after.push_back({gun, n - 1, false});
        auto gone = live.reconcile(after);
        check(gone && !gone->keep);
        if (n > 1) {
            check(gone->available(after.front()) == n - 1);
            check(gone->consume(gun, n - 1));
            check(!live.reconcile({{gun, n - 1, true}}));
        }
        check(gone->matches({}));
        check(!live.reconcile({{gun, n + 1, false}}));
        if (n > 2) check(!live.reconcile({{gun, n - 2, false}}));
    }
    LiveHand mixed{1, {{gun, 3, true}, {legendary, 1, false}, {quest, 1, false}, {other, 1, false}}};
    Stacks reordered{{quest, 1, false}, {other, 1, false}, {gun, 2, false}, {legendary, 1, false}};
    auto plan = mixed.reconcile(reordered);
    check(plan && !plan->keep && plan->matches(reordered));
    check(plan->available(reordered[0]) == 0 && !plan->consume(quest, 1));
    check(plan->available(reordered[1]) == 1 && plan->available(reordered[2]) == 2);
    check(plan->consume(legendary, 1) && !plan->matches(reordered));
    reordered.pop_back();
    check(plan->matches(reordered) && !mixed.reconcile(reordered));
    check(plan->consume(other, 1) && plan->consume(gun, 2) && plan->matches({{quest, 1, false}}));
    LiveHand single{1, {{gun, 1, true}, {legendary, 1, false}}};
    auto spare = single.reconcile({{legendary, 1, false}});
    check(spare && spare->available(spare->expected.front()) == 1);
    check(!single.reconcile({{legendary, 1, true}}));
    check(!single.reconcile({{other, 1, false}, {legendary, 1, false}}));
    check(!single.reconcile({{gun, 1, false}, {gun, 1, false}}));
    check(!LiveHand{1, {{gun, 1, true}, {gun, 1, false}}}.reconcile({{gun, 1, false}}));
    check(!LiveHand{1, {{gun, 1, true}, {other, 1, true}}}.reconcile({{gun, 1, false}, {other, 1, false}}));
    check(!LiveHand{1, {{gun, 1, false}}}.reconcile({{gun, 1, false}}));
    DeathGuard switched;
    switched.hand = single;
    switched.remember(1, true);
    switched.remember(2, true);
    check(switched.conflict && !switched.allows(2, false));
}
