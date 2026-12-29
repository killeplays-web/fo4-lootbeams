#pragma once
// Exact runtime 1.11.240 native Havok linear impulse. Derived from
// ApplyHavokImpulseFunctor::Run at RVA 0x1151D80; no Papyrus stack or VM.
#include "lootbeams/launch.hpp"
#include <bit>
#include <cstring>
namespace lootbeams::deathdrop {
enum class LaunchResult { retry, skip, applied, unconfirmed };
inline const char* launchReason = "not ready"; // task-confined
using WorldLockFn = void (*)(RE::hknpBSWorld*);
using ImpulseFn = void (*)(RE::hknpBSWorld*, std::uint32_t, const RE::hkVector4&);
struct NativeLaunchAPI {
    REL::Relocation<WorldLockFn> lock{REL::ID(2277691)};
    REL::Relocation<WorldLockFn> unlock{REL::ID(2277692)};
    REL::Relocation<ImpulseFn> impulse{REL::ID(2721630)};
    ImpulseFn angular = nullptr;
    bool valid = false;
    NativeLaunchAPI() {
        // Verify code signatures in addition to the runtime version guard.
        constexpr unsigned char l[]{0x48, 0x81, 0xC1, 0xD8, 0x06, 0x00, 0x00, 0xE9};
        constexpr unsigned char i[]{0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
                                    0xEC, 0x20, 0x8B, 0xDA, 0x48, 0x8B, 0xF9};
        auto base = REX::FModule::GetExecutingModule().GetBaseAddress();
        valid = lock.address() == base + 0x1873020 && unlock.address() == base + 0x1873040 &&
                impulse.address() == base + 0x1872940 &&
                std::memcmp(reinterpret_cast<const void*>(lock.address()), l, sizeof(l)) == 0 &&
                std::memcmp(reinterpret_cast<const void*>(unlock.address()), l, sizeof(l)) == 0 &&
                std::memcmp(reinterpret_cast<const void*>(impulse.address()), i, sizeof(i)) == 0;
        constexpr unsigned char wrapper[]{0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x20,
                                          0x8b,0xda,0x48,0x8b,0xf9,0xe8,0x1c,0xce,0x9e,0xff};
        constexpr unsigned char store[]{0x0f,0x58,0x63,0x50,0x0f,0x11,0x63,0x50};
        if (valid && !std::memcmp(reinterpret_cast<const void*>(base+0x1872970),wrapper,sizeof(wrapper)) &&
            !std::memcmp(reinterpret_cast<const void*>(base+0x125f8c1),store,sizeof(store)))
            angular = reinterpret_cast<ImpulseFn>(base+0x1872970);
        if (valid) {
            REX::INFO("Native Havok impulse API verified for 1.11.240");
        } else {
            REX::WARN("Native Havok impulse ABI mismatch; launch disabled");
        }
    }
};
struct NativeWorldGuard {
    NativeLaunchAPI& api;
    RE::hknpBSWorld* world;
    NativeWorldGuard(NativeLaunchAPI& a, RE::hknpBSWorld* w) : api(a), world(w) { api.lock(world); }
    ~NativeWorldGuard() { api.unlock(world); }
    NativeWorldGuard(const NativeWorldGuard&) = delete;
    NativeWorldGuard& operator=(const NativeWorldGuard&) = delete;
};
inline launch::Vector readMotionVelocity(const RE::hknpMotion* motion) {
    // The actual engine impulse helper reads/adds/stores a vector at +0x40.
    launch::Vector v{};
    std::memcpy(&v, reinterpret_cast<const std::byte*>(motion) + 0x40, sizeof(v));
    return v;
}
inline float readInverseMass(const RE::hknpMotion* motion) {
    // Engine unpacks 4 high-half floats from +0x20; lane 3 is inverse mass.
    std::uint16_t high{};
    std::memcpy(&high, reinterpret_cast<const std::byte*>(motion) + 0x26, sizeof(high));
    return std::bit_cast<float>(std::uint32_t(high) << 16);
}
inline LaunchResult nativeLaunch(RE::TESObjectREFR& ref, float x, float y, unsigned strength, unsigned spin = 0, bool fountain = false) {
    static NativeLaunchAPI api;
    if (!api.valid) {
        launchReason = "ABI mismatch";
        return LaunchResult::skip;
    }
    auto cell = ref.GetParentCell();
    auto root = ref.Get3D();
    if (!cell || !root || !root->parent) {
        launchReason = "3D not attached";
        return LaunchResult::retry;
    }
    auto bhk = cell->GetbhkWorld();
    if (!bhk || !bhk->m_worldNP) {
        launchReason = "no cell physics world";
        return LaunchResult::retry;
    }
    RE::hkRefPtr<RE::hknpBSWorld> worldHold = bhk->m_worldNP;
    auto world = worldHold.get();
    NativeWorldGuard guard(api, world);
    // The outer write lock mirrors the engine's own functor. Never apply
    // from an active simulation stage; recheck ownership after acquiring it.
    if (world->m_simulationStage.get() != RE::hknpWorld::SimulationStage::kDone ||
        ref.GetParentCell() != cell || ref.Get3D() != root || bhk->m_worldNP.get() != world) {
        launchReason = "world busy or changed";
        return LaunchResult::retry;
    }
    auto collision = RE::bhkUtilFunctions::FindFirstCollisionObject(root);
    if (!collision) {
        launchReason = "no collision";
        return LaunchResult::retry;
    }
    auto system = collision->GetPhysicsSystem();
    if (!system || !system->systemInstance || system->systemInstance->m_world.get() != world) {
        launchReason = "body not in cell world";
        return LaunchResult::retry;
    }
    // A multi-body system may have constraints or shared motions. Never
    // launch a single component of a complex physics object.
    if (system->systemInstance->m_bodyIds.size() != 1 || !system->systemInstance->m_constraintIds.empty()) {
        launchReason = "complex physics system";
        return LaunchResult::skip;
    }
    RE::hknpBodyId id{};
    collision->GetBodyId(id);
    auto& bodies = world->m_bodyManager.m_bodies;
    if (!id.m_value || id.m_value == 0x7FFFFFFFu || !bodies.data() ||
        id.m_value >= static_cast<unsigned>(std::max(0, bodies.capacity())) ||
        system->systemInstance->m_bodyIds[0].m_value != id.m_value) {
        launchReason = "invalid body ID";
        return LaunchResult::retry;
    }
    auto body = bodies.data() + id.m_value;
    if (body->m_id.m_value != id.m_value || !body->m_shape || body->m_broadPhaseId == 0xFFFFFFFFu) {
        launchReason = "body not added";
        return LaunchResult::retry;
    }
    if (!body->m_flags.any(RE::hknpCollisionFlagsEnum::kIsDynamic) ||
        body->m_flags.any(RE::hknpCollisionFlagsEnum::kIsStatic, RE::hknpCollisionFlagsEnum::kIsKeyframed)) {
        launchReason = "not a dynamic body";
        return LaunchResult::skip;
    }
    const auto motionID = body->m_motionId;
    auto& motions = world->m_motionManager.m_motions;
    if (!motionID.m_value || motionID.m_value >= static_cast<unsigned>(std::max(0, motions.capacity()))) {
        launchReason = "invalid motion ID";
        return LaunchResult::retry;
    }
    auto motion = world->AccessMotion(motionID);
    if (!motion) {
        launchReason = "no motion";
        return LaunchResult::retry;
    }
    auto before = readMotionVelocity(motion);
    float invMass = readInverseMass(motion);
    auto plan = launch::plan(before, invMass, x, y, strength, fountain);
    if (!plan) {
        launchReason = "unsafe or unnecessary velocity adjustment";
        return LaunchResult::skip;
    }
    const RE::hkVector4 impulse{plan->impulse.x, plan->impulse.y, plan->impulse.z, 0.f};
    // Same native wrapper used by vanilla; adds rather than overwrites
    // velocity and handles body activation internally.
    api.impulse(world, id.m_value, impulse);
    // No retry once the engine has received an impulse, even if readback
    // fails or the requested motion is clipped by physics.
    if (body->m_motionId.m_value != motionID.m_value) {
        launchReason = "motion changed after impulse";
        return LaunchResult::unconfirmed;
    }
    auto afterMotion = world->AccessMotion(motionID);
    if (!afterMotion) {
        launchReason = "motion unavailable after impulse";
        return LaunchResult::unconfirmed;
    }
    auto after = readMotionVelocity(afterMotion);
    if (spin && api.angular && launch::finite(after) && after.z > before.z + .01f) {
        // Bound angular velocity change by the largest inverse principal inertia.
        const auto bytes = reinterpret_cast<const std::byte*>(afterMotion);
        std::uint16_t inertia[3]{};
        std::memcpy(inertia, bytes + 0x20, sizeof(inertia));
        launch::Vector w{};
        std::memcpy(&w, bytes + 0x50, sizeof(w));
        float peak = 0.f;
        for (auto lane : inertia) {
            float value = std::bit_cast<float>(std::uint32_t(lane) << 16);
            if (!std::isfinite(value) || value <= 0.f || value > 1.e7f) { peak=0.f; break; }
            peak = std::max(peak,value);
        }
        if (peak >= .001f && launch::finite(w) && w.x*w.x+w.y*w.y+w.z*w.z < 16.f) {
            const float magnitude = std::min(1.f, float(std::min(spin,12u))/peak);
            const float k = magnitude/std::sqrt(x*x+y*y+.13f*.13f);
            RE::hkVector4 torque{-y*k, x*k, .13f*k, 0.f};
            api.angular(world,id.m_value,torque);
            REX::INFO("Midget spin {:08X}: applied angular impulse {:.5f}",ref.GetFormID(),magnitude);
        }
    }
    REX::INFO(
        "Native impulse {:08X}: body {}, invMass {:.4f}, velocity z {:.3f} -> {:.3f} m/s (planned +{:.3f})",
        ref.GetFormID(), id.m_value, invMass, before.z, after.z, plan->delta.z);
    if (!launch::finite(after) || after.z - before.z < .01f) {
        launchReason = "no upward velocity readback";
        return LaunchResult::unconfirmed;
    }
    launchReason = "upward velocity verified";
    return LaunchResult::applied;
}
} // namespace lootbeams::deathdrop
