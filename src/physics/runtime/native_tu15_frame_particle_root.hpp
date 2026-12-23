#pragma once
#include "physics/runtime/native_tu15_frame_collision_ray.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_particle_root {
using native_collision_ray_detail::Arguments;
using native_collision_ray_detail::PreparedArguments;
using native_frame_collision_ray::Owner;
using native_frame_collision_ray::Services;
using Word = std::uint32_t;
using Abi = SourcePhysicsWorldRuntimeAbi;
using FP = SourcePhysicsFactoryFloatingPoint;

inline constexpr Word entry = 0x16c620;
struct Counts {
    unsigned long long calls{}, published{}, direct{}, faults{};
    ~Counts() {
        if (calls) std::fprintf(stderr, "Native particle root ray: calls=%llu published=%llu direct=%llu "
            "refused=%llu resumed=%llu faults=%llu arguments=%llu stores=%llu\n",
            calls, published, direct, calls-published, published-direct-faults, faults,
            6*direct, 7*published);
    }
};
inline Counts *counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS");
    if (!enabled) return nullptr;
    thread_local Counts seen;
    return &seen;
}
inline bool reference() {
    static const bool disabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_PARTICLE_ROOT", "HALO2_REFERENCE_NATIVE_FRAME_TICK",
                 "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_WRITE_DISPATCH",
                 "HALO2_REFERENCE_LITERAL_INSTRUCTIONS", "HALO2_INSTRUCTION_CENSUS",
                 "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (const auto *p = std::getenv(key); p && *p) return true;
        return false;
    }();
    return disabled || native_frame_collision_ray::reference(native_frame_collision_ray::contact);
}

// A particle query is a native World root. Keep its return address and
// every original argument byte visible, including the logical store count.
// A rejected write lease has not written a prefix or invoked an observer.
inline bool prepare(const Owner &owner, const Arguments &args) {
    if (reference()) return false;
    auto *stats = counts();
    if (stats) ++stats->calls;
    const auto sp = args.entry_esp;
    const std::array packet{0x60300000u, args.mask, args.origin, args.displacement,
                            args.ignore_first, args.ignore_second, args.result};
    if (!owner.receipts || !owner.unwatched || sp < owner.low ||
        std::uint64_t(sp) + sizeof(packet) > owner.high ||
        !owner.unwatched(owner.receipts, sp, sizeof(packet)) ||
        !source_runtime_try_write_words(owner.bank, sp, packet, owner.serial, {&owner.receipts, 1}))
        return false;
    if (stats) ++stats->published;
    return true;
}

// Use the same live owner and FP boundary as the shared entry. The prepared
// values are usable only if they still match the committed arguments after
// the World installed the query bindings. Failure resumes at dispatch with
// the first seven writes already committed.
template<class Live, class Target>
bool deliver(const Owner &owner, const Services &services, Abi &abi, FP fp,
             const Arguments &args, Target target) {
    if (reference() || abi.gp[4] != args.entry_esp || abi.active_mmx || abi.x87_depth ||
        !abi.floating_point || !services.immutable_instruction_cursor.identifies(services) ||
        !native_required_owner_policy_detail::preserves_instruction_policy(services))
        return false;
    physics_step_detail::FpScope scope(fp);
    const SourcePhysicsContactRecordObserver observer;
    Live child{owner.bank, observer, services, SourcePhysicsContactImage::TitleUpdate15};
    child.load(abi);
    try {
        if (!PreparedArguments::try_deliver(child, args, target)) return false;
    } catch (...) {
        abi = child.save();
        if (auto *stats = counts()) ++stats->faults;
        throw;
    }
    abi = child.save();
    if (auto *stats = counts()) ++stats->direct;
    return true;
}
bool enter(const Owner &, const Services &, Abi &, FP, const Arguments &);
} // namespace halo2::native_frame_particle_root
