#include "lootbeams/loot.hpp"
#include <cstdlib>
#include <limits>
#include "lootbeams/items.hpp"
using namespace lootbeams;
void check(bool ok) {
    if (!ok) {
        std::abort();
    }
}
int main() {
    auto form = loot::parse(" Example.esl | 0x8f0 ");
    check(form && form->plugin == "Example.esl" && form->id == 0x8f0);
    check(loot::parse("FE012800")->id == 0xFE012800);
    for (auto s : {"", "0", "|800", "x.esp|01000800", "x|", "123Z", "xx", "FFFFFFFF1"}) {
        check(!loot::parse(s));
    }
    check(loot::byValue(49, false).tier == Tier::common);
    check(loot::byValue(50, false).tier == Tier::uncommon);
    check(loot::byValue(250, false).tier == Tier::rare);
    check(loot::byValue(1000, false).tier == Tier::epic);
    check(loot::byValue(1, true).tier == Tier::legendary);
    check(!loot::allowed(Tier::epic, 0, true) && loot::allowed(Tier::legendary, 4, true));
    check(!loot::allowed(Tier::rare, 3, false));
    check(loot::apparel(24,4,false).tier == Tier::common);
    check(loot::apparel(30,0,false).tier == Tier::uncommon);
    check(loot::apparel(0,5,false).tier == Tier::uncommon);
    check(loot::apparel(250,0,false).tier == Tier::rare);
    check(loot::apparel(30,20,false).tier == Tier::rare);
    check(loot::apparel(0,50,false).tier == Tier::epic);
    check(loot::apparel(1000,5,false).tier == Tier::epic);
    check(loot::apparel(1000,50,true).tier == Tier::legendary);
    const auto gold = loot::byValue(1, true);
    const loot::RollThresholds rolls;
    check(rolls.promote(gold, 100, 124).tier == Tier::legendary);
    check(rolls.promote(gold, 100, 125).tier == Tier::seraph);
    check(rolls.promote(gold, 100, 149).tier == Tier::seraph);
    check(rolls.promote(gold, 100, 150).tier == Tier::pearlescent);
    check(rolls.promote(gold, 0, 100).tier == Tier::legendary);
    check(rolls.promote(gold, 100, std::numeric_limits<float>::infinity()).tier == Tier::legendary);
    check(rolls.promote(loot::byValue(1000, false), 50, 200).tier == Tier::epic);
    check(loot::RollThresholds{30, 20}.promote(gold, 100, 130).tier == Tier::seraph);
    check(loot::allowed(Tier::seraph, 4, true) && loot::allowed(Tier::pearlescent, 4, true));
    check(!loot::allowed(Tier::collectible, 0, true) && !loot::allowed(Tier::drug, 0, true));
    check(priority({1, Tier::pearlescent, 5}, 500, true) < priority({2, Tier::drug, 5}, 500, true));

    using items::Kind;
    items::Markers tags;
    tags.keyword("FeaturedItem");
    check(tags.identify(false, true, false, "Notice") == Kind::none);
    check(tags.identify(false, false, false, "SetDressing/Bobbleheads/BGUN.nif") == Kind::bobblehead);
    check(tags.identify(false, false, false, "DLC04_NukaWorldRecipeBook01.nif") == Kind::recipe);
    check(tags.identify(false, false, false, "Props/MagazineBurnt01.nif") == Kind::none);
    tags.keyword("PerkMagKeyword");
    check(tags.identify(false, true, false, "Everyday Chef") == Kind::magazine);
    check(tags.identify(false, true, false, "Commonwealth Weaponry Catalog") == Kind::magazine);
    tags = {};
    tags.keyword("ObjectTypeLooseMod");
    check(tags.identify(false, false, false, "Rifle Magazine") == Kind::none);
    tags = {};
    tags.keyword("ObjectTypeChem");
    check(tags.identify(true, false, true, "Jet") == Kind::drug);
    tags.keyword("ObjectTypeStimpak");
    check(tags.identify(true, false, false, "CurieHealthpak") == Kind::medicine);
    tags = {};
    tags.keyword("ObjectTypeFood");
    check(tags.identify(true, false, false, "Stew") == Kind::food);
    tags = {};
    tags.keyword("ObjectTypeNukaCola");
    check(tags.identify(true, false, false, "Nuka-Cola Lime") == Kind::food);
    const auto objective = styles[static_cast<unsigned>(Tier::collectible)].color;
    const auto pearl = styles[static_cast<unsigned>(Tier::pearlescent)].color;
    check(objective.r == pearl.r && objective.g == pearl.g && objective.b == pearl.b);
    check(items::beam(Kind::medicine) == items::beam(Kind::food));
    check(items::beam(Kind::drug) == Tier::drug && items::beam(Kind::recipe) == Tier::collectible);
}
