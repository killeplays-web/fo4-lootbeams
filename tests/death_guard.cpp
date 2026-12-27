#include "lootbeams/death_guard.hpp"
#include <cstdlib>
using lootbeams::deathdrop::DeathGuard;
void check(bool ok) { if (!ok) std::abort(); }
int main() {
    DeathGuard guard;
    check(guard.allows(1, false));   // unrelated spare remains independently eligible
    guard.remember(3, false);        // grenade does not reserve unrelated weapon bases
    check(guard.allows(1, false));
    guard.remember(1, true);
    check(!guard.allows(1, true));
    check(!guard.allows(1, false));  // cleared flag or ambiguous second stack
    check(!guard.allows(3, false));
    check(guard.allows(2, false));   // unrelated spare
    check(!guard.allows(2, true));   // equipped after snapshot

    DeathGuard unknownHand;
    unknownHand.reserved.insert(0x100);  // hand/base identity remains ambiguous
    check(!unknownHand.canDrop());
    check(!unknownHand.allows(0x100, false)); // never touch the ambiguous base
    check(unknownHand.allows(0x200, false));  // unrelated eligible inventory can proceed
    check(!unknownHand.allows(0x200, true));  // independently reject equipped stacks
    auto pending = guard;
    pending.remember(2, true);
    check(!pending.allows(1, false) && !pending.allows(2, false));
    check(pending.allows(4, false));

    using namespace lootbeams::deathdrop;
    DeathGuard insect;
    insect.creature = creatureLoot(true, true, false, false);
    check(insect.allows(0xFA2FB, false)); // loose Shishkebab on a bug
    check(!insect.allows(0xFA2FB, true));
    insect.remember(12, false);
    check(!insect.allows(12, false));
    check(creatureLoot(true, false, false, false));
    check(!creatureLoot(false, false, false, false));
    check(!creatureLoot(true, true, true, false));
    check(!creatureLoot(true, false, false, true));
    const Identity gun{{5, 7}, 100, 1, false};
    const Identity legendary{{5, 7, 11}, 100, 2, false};
    const Identity other{{5, 7}, 100, 3, false};
    const Identity quest{{5, 7}, 100, 4, true};
    for (unsigned n = 1; n <= 64; ++n) {
        LiveHand live{1, {{gun, n, true}}};
        for (bool equipped : {false, true}) {
            auto plan = live.reconcile({{gun, n, equipped}});
            check(plan && plan->keep && plan->available(plan->expected.front()) == n - 1);
            check(!plan->consume(plan->expected.front(), n));
            if (n > 1) check(plan->consume(plan->expected.front(), n - 1));
            check(plan->matches({{gun, 1, equipped}}));
            check(plan->available(plan->expected.front()) == 0);
            check(!plan->consume(plan->expected.front(), 1));
        }
        Stacks after;
        if (n > 1) after.push_back({gun, n - 1, false});
        auto gone = live.reconcile(after);
        check(gone && !gone->keep);
        if (n > 1) {
            check(gone->available(after.front()) == n - 1);
            check(gone->consume(after.front(), n - 1));
            // Remainder still flagged equipped: keep one more, never one too few.
            auto flagged = live.reconcile({{gun, n - 1, true}});
            check(flagged && flagged->available(flagged->expected.front()) == n - 2);
        }
        check(gone->matches({}));
        check(!live.reconcile({{gun, n + 1, false}}));
        if (n > 2) check(!live.reconcile({{gun, n - 2, false}}));
    }
    LiveHand mixed{1, {{gun, 3, true}, {legendary, 1, false}, {quest, 1, false}, {other, 1, false}}};
    Stacks reordered{{quest, 1, false}, {other, 1, false}, {gun, 2, false}, {legendary, 1, false}};
    auto plan = mixed.reconcile(reordered);
    check(plan && !plan->keep && plan->matches(reordered));
    check(plan->available(reordered[0]) == 0 && !plan->consume(reordered[0], 1));
    check(plan->available(reordered[1]) == 1 && plan->available(reordered[2]) == 2);
    check(plan->consume(Stack{legendary, 1, false}, 1) && !plan->matches(reordered));
    reordered.pop_back();
    check(plan->matches(reordered) && !mixed.reconcile(reordered));
    check(plan->consume(Stack{other, 1, false}, 1) && plan->consume(Stack{gun, 2, false}, 2));
    check(plan->matches({{quest, 1, false}}));
    LiveHand single{1, {{gun, 1, true}, {legendary, 1, false}}};
    auto spare = single.reconcile({{legendary, 1, false}});
    check(spare && spare->available(spare->expected.front()) == 1);
    check(!single.reconcile({{legendary, 1, true}}));
    check(!single.reconcile({{other, 1, false}, {legendary, 1, false}}));
    check(!single.reconcile({{gun, 2, false}, {legendary, 1, false}}));
    // Split layout: 1 equipped + 2 loose of the same identity.
    const Stack held{gun, 1, true}, loose{gun, 2, false};
    LiveHand split{1, {loose, held}};
    auto both = split.reconcile({held, loose});
    check(both && both->available(held) == 0 && both->available(loose) == 2);
    check(both->consume(loose, 2) && both->matches({held}));
    auto taken = split.reconcile({loose});
    check(taken && !taken->keep && taken->available(loose) == 2);
    // Flag cleared before the engine removed anything: exactly one copy stays.
    for (const Stacks& now : {Stacks{{gun, 1, false}, loose}, Stacks{loose, loose}, Stacks{{gun, 3, false}}}) {
        LiveHand hand{1, {{gun, total(now, gun) - 2, true}, loose}};
        auto plan2 = hand.reconcile(now);
        check(plan2 && plan2->keep);
        unsigned removed = 0;
        for (std::size_t i = 0; i < plan2->expected.size();) {
            const auto stack = plan2->expected[i];
            const auto n = plan2->available(stack);
            if (!n) { ++i; continue; }
            check(plan2->consume(stack, n));
            removed += n;
            i = 0;
        }
        check(removed == total(now, gun) - 1 && total(plan2->expected, gun) == 1);
    }
    check(!split.reconcile({{gun, 1, false}}));
    check(!LiveHand{1, {{gun, 1, true}, {other, 1, true}}}.reconcile({{gun, 1, false}, {other, 1, false}}));
    check(!LiveHand{1, {{gun, 1, false}}}.reconcile({{gun, 1, false}}));
    LiveHand duplicatedFlags{1, {{gun, 2, true}, {gun, 1, true}}};
    auto merged = duplicatedFlags.reconcile({{gun, 3, true}});
    check(merged && merged->keep && merged->available(merged->expected.front()) == 2);
    check(merged->matches({{gun, 1, true}, {gun, 2, false}}));
    check(!merged->matches({{gun, 3, false}}));
    LiveHand actual{1, {{gun, 3, true}, {other, 2, true}}};
    actual.actual = gun;
    auto resolved = actual.reconcile({{gun, 2, false}, {other, 2, false}});
    check(resolved && !resolved->keep && resolved->available(resolved->expected.front()) == 2);
    check(!actual.reconcile({{gun, 3, false}, {other, 1, false}}));
    DeathGuard switched;
    switched.hand = single;
    switched.remember(1, true);
    switched.remember(2, true);
    check(switched.conflict && !switched.allows(2, false));

    const Stacks original{{gun, 3, true}, {other, 1, false}, {legendary, 1, false}};
    const Stacks after{{legendary, 1, false}, {gun, 2, false}, {other, 1, false}};
    check(worldMatch(original, after, gun));
    check(!worldMatch(original, after, other));
    check(!worldMatch(original, original, gun));
    check(availableLoot(after[1], after, original, false, true, true) == 2);
    check(availableLoot(after[1], after, original, false, false, true) == 1);
    check(availableLoot(original[0], original, original, false, false, true) == 2);
    check(availableLoot({legendary, 1, true}, original, {}, true, false, true) == 1);
    check(!availableLoot({quest, 1, true}, original, {}, true, false, true));
    check(debited(after, 0, 1, {after[2], after[1]}));
    check(!debited(after, 0, 1, {after[0], after[1]}));
    check(!debited(after, 1, 3, {}));
    check(!debited(after, 3, 1, after));
    check(!readable({{gun, 65536, false}}));
}
