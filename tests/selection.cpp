#include "lootbeams/selection.hpp"
#include <cstdlib>
#include <limits>
#include <random>
#include <iostream>
using namespace lootbeams;

void check(bool ok) {
    if (!ok) {
        std::abort();
    }
}
struct Item {
    Priority rank;
    Key key;
};

int main() {
    std::mt19937 random(12345);
    std::vector<Item> best, all;
    // Compare every slot with a full sort at typical and worst-case tracking counts.
    for (unsigned count : {0u, 1u, 32u, 64u, 65u, 4096u}) {
        Ranking ranking(best);
        all.clear();
        for (Key key = 1; key <= count; ++key) {
            Candidate c{key, static_cast<Tier>(random() % 5), float(random() % 1800)};
            Item item{priority(c, 1800, false), key};
            ranking.add(item);
            all.push_back(item);
            check(best.size() <= maxCandidates);
        }
        ranking.finish();
        std::sort(all.begin(), all.end(), [](auto& a, auto& b) { return a.rank < b.rank; });
        check(best.size() == std::min(count, maxCandidates));
        FrameIndex index{std::span<Item>(best)};
        check(!index.find(0));
        for (unsigned i = 0; i < best.size(); ++i) {
            check(best[i].key == all[i].key);
            check(index.find(best[i].key) == i);
        }
        if (count > maxCandidates) {
            check(!index.find(all.back().key));
        }
    }

    LightPlan plan;
    auto nan = std::numeric_limits<float>::quiet_NaN();
    for (Candidate c : std::array<Candidate, 5>{{{1, Tier::rare, nan},
                                                 {2, Tier::rare, 850},
                                                 {0, Tier::common, 0},
                                                 {4, Tier::rare, -1},
                                                 {5, static_cast<Tier>(styles.size()), 0}}}) {
        plan.add(c, 0, 850);
    }
    check(plan.select(64).empty());
    plan.add({1, Tier::rare, 100, false, false}, 0, 850);
    plan.add({2, Tier::rare, 150, false, true}, 1, 850);
    check(plan.select(1).front().index == 1);
    plan.add({3, Tier::rare, 160, true, true}, 2, 850);
    check(plan.select(1).front().index == 2);
    plan.add({4, Tier::legendary, 10}, 3, 850);
    check(plan.select(1).front().index == 3);
    check(plan.select(0).empty());
    LightPlan tied;
    for (unsigned i = 0; i < 64; ++i) {
        tied.add({64 - i, Tier::common, 1}, i, 100);
    }
    for (unsigned limit : {0u, 1u, 4u, 32u, 64u, 100u}) {
        auto chosen = tied.select(limit);
        check(chosen.size() == std::min(limit, 64u));
        for (unsigned i = 0; i < chosen.size(); ++i) {
            check(chosen[i].index == 63 - i);
        }
    }
    std::cout << "Selection tests passed\n";
}
