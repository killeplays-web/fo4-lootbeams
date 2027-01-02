#pragma once
#include <RE/Fallout.h>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#ifdef ERROR
#undef ERROR
#endif
#ifdef near
#undef near
#endif
#ifdef far
#undef far
#endif
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lootbeams::legendaryapi {
struct B21LegendaryApi {
    std::uint32_t size;
    bool (*ready)();
    RE::ActorValueInfo* (*rankValue)();
    int (*itemStars)(const RE::TESBoundObject*, const RE::ExtraDataList*);
    int (*itemStarsOf)(const RE::TESBoundObject*, const RE::ExtraDataList*, const RE::BGSObjectInstanceExtra*);
    int (*starSlot)(const RE::BGSMod::Attachment::Mod*);
};
inline const B21LegendaryApi* get() noexcept {
    static std::atomic<const B21LegendaryApi*> cached{};
    if (const auto* value = cached.load(std::memory_order_acquire)) return value;
    auto module = ::GetModuleHandleW(L"FusionFramework.dll");
    if (!module) return nullptr;
    using Find = const void* (__cdecl*)(std::string_view);
    constexpr char exportName[] = "?Find@api@fusionframework@@YAPEBXV?$basic_string_view@DU?$char_traits@D@std@@@std@@@Z";
    auto find = reinterpret_cast<Find>(::GetProcAddress(module, exportName));
    if (!find) return nullptr;
    auto* table = static_cast<const B21LegendaryApi*>(find("B21_Legendary"));
    constexpr auto required = offsetof(B21LegendaryApi, starSlot) + sizeof(((B21LegendaryApi*)nullptr)->starSlot);
    if (!table || table->size < required || !table->itemStars || !table->starSlot) return nullptr;
    cached.store(table, std::memory_order_release);
    return table;
}
} // namespace lootbeams::legendaryapi
