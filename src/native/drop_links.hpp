#pragma once
#include <RE/B/BSSimpleList.h>
#include <RE/E/ExtraDataList.h>
#include <cstring>
#include <vector>

namespace lootbeams::deathdrop::links {
// AE 1.11.240 only. The engine owns the records and their lifetimes. Only
// snapshot handles under the list lock, never resolve or register under it.
struct DroppedItems : RE::BSExtraData {
    RE::BSSimpleList<RE::ObjectRefHandle> handles;
};
struct Dropper : RE::BSExtraData {
    RE::ObjectRefHandle actor;
};
struct Count : RE::BSExtraData {
    std::uint16_t value;
};
static_assert(sizeof(RE::BSExtraData) == 0x18 && sizeof(DroppedItems) == 0x28);
static_assert(sizeof(Dropper) == 0x20 && sizeof(Count) == 0x20);
static_assert(static_cast<unsigned>(RE::EXTRA_DATA_TYPE::kDroppedItemList) == 0x39 &&
              static_cast<unsigned>(RE::EXTRA_DATA_TYPE::kItemDropper) == 0x38 &&
              static_cast<unsigned>(RE::EXTRA_DATA_TYPE::kCount) == 0x24);

inline std::vector<RE::ObjectRefHandle> snapshot(RE::Actor& actor) {
    std::vector<RE::ObjectRefHandle> result;
    auto extra = actor.extraList;
    if (!extra) return result;
    RE::BSAutoReadLock lock(extra->extraRWLock);
    auto list = static_cast<DroppedItems*>(extra->extraData.GetByType(RE::EXTRA_DATA_TYPE::kDroppedItemList));
    if (list) {
        for (auto h : list->handles) {
            if (h) result.push_back(h);
            if (result.size() >= 256) break;
        }
    }
    return result;
}
inline RE::ObjectRefHandle owner(RE::TESObjectREFR& ref) {
    auto extra = ref.extraList;
    if (!extra) return {};
    RE::BSAutoReadLock lock(extra->extraRWLock);
    auto data = static_cast<Dropper*>(extra->extraData.GetByType(RE::EXTRA_DATA_TYPE::kItemDropper));
    return data ? data->actor : RE::ObjectRefHandle{};
}
inline bool single(RE::TESObjectREFR& ref) {
    auto extra = ref.extraList;
    if (!extra) return false;
    RE::BSAutoReadLock lock(extra->extraRWLock);
    auto count = static_cast<Count*>(extra->extraData.GetByType(RE::EXTRA_DATA_TYPE::kCount));
    return !count || count->value == 1;
}
inline bool contains(RE::Actor& actor, RE::ObjectRefHandle h) {
    auto list = snapshot(actor);
    return std::find(list.begin(), list.end(), h) != list.end();
}
inline bool attach(RE::Actor& actor, RE::TESObjectREFR& ref) {
    if (!actor.extraList || !single(ref) || ref.IsDeleted() || ref.IsDisabled()) return false;
    auto corpse = actor.GetHandle();
    auto world = ref.GetHandle();
    if (!corpse || !world) return false;
    auto current = owner(ref);
    if (current) return current == corpse && contains(actor, world);
    // Native Actor::DropObject callers register each returned reference once.
    // This performs both writes and sets the game's change flag for saves.
    using Register = void (*)(RE::TESObjectREFR*, RE::TESObjectREFR*);
    static REL::Relocation<Register> link{REL::ID(2202703)};
    static const bool valid = [] {
        constexpr unsigned char signature[]{0x48,0x85,0xd2,0x0f,0x84,0x83,0,0,0,0x48,0x89,0x5c,0x24,8,0x57};
        auto base = REX::FModule::GetExecutingModule().GetBaseAddress();
        return link.address() == base + 0x566B80 &&
               std::memcmp(reinterpret_cast<const void*>(link.address()),signature,sizeof(signature)) == 0;
    }();
    if (!valid) return false;
    link(&actor, &ref);
    return owner(ref) == corpse && contains(actor, world);
}
} // namespace lootbeams::deathdrop::links
