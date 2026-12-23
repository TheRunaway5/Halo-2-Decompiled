#pragma once
#include "physics/runtime/native_tu15_frame_convex_bounds.hpp"
#include "physics/runtime/native_tu15_frame_live_state.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/native_observed_inline_sphere_bounds.hpp"
#include <cstdio>

namespace halo2::native_frame_convex_bounds {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

inline bool reference() {
    static const bool value = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_CONVEX_BOUNDS", "HALO2_REFERENCE_COMPONENT_UPDATES",
             "HALO2_REFERENCE_SCOPED_ACCESS", "HALO2_REFERENCE_EMPTY_FP_TRANSFER",
             "HALO2_REFERENCE_SCALAR_STACK_POPS", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
             "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
             "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference();
    }();
    return value;
}
struct Counts {
    unsigned long long calls{}, direct{}, policy{}, frame{}, target{}, faults{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native convex bounds: calls=%llu direct=%llu reads=%llu policy=%llu frame=%llu target=%llu faults=%llu\n",
            calls, direct, 3 * direct, policy, frame, target, faults);
    }
};
inline Counts *metrics() {
    static const bool active = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!active) return nullptr;
    thread_local Counts counts;
    return &counts;
}

template<class Live, class Project> void deliver(State &parent, const Call &call, Project project) {
    Live live{parent.memory,parent.observe,parent.services,parent.image};
    native_frame_tick::copy_live_state(live,parent);
    try {
        native_observed_inline_sphere_bounds::convex_box<true>(live,project,call);
    } catch (...) {
        native_frame_tick::copy_live_state(parent,live);
        throw;
    }
    native_frame_tick::copy_live_state(parent,live);
}

template<class World> class Scope final {
    const Owner owner_;
    const Services &services_;
    const World &world_;
    const Entry entry_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *ctx, State &s, void *data, Issue issue) {
        return static_cast<const Scope *>(ctx)->invoke(s,data,issue);
    }};

    std::optional<Word> invoke(State &s, void *context, Issue issue) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        auto *counts = metrics();
        if (counts) ++counts->calls;
        if (!entry_ || !native_motion_transfer::admit(world_,owner_,services_,s,&owner_.cursor) ||
            owner_.cursor != 0x2e5e8eu || s.fp.top || (s.other_flags & 0x400u)) {
            if (counts) ++counts->policy;
            return issue(context).target;
        }
        // The parent's first argument is still in EDI. Protect all four
        // PUSHes, both convex-box saves, the FSTP destination, the aligned
        // projection scratch and the output before forwarding any word.
        const auto sp = s.gp[4], output = s.gp[7];
        using Range = SourceRuntimeNativeWriteRange;
        const auto overlaps = [](Word a,Word size,Word b,Word bytes) {
            return std::uint64_t(a)+size > b && std::uint64_t(b)+bytes > a;
        };
        if ((sp & 15u) || sp < 64u || sp - 64u < owner_.low ||
            std::uint64_t(sp)+16u != (s.gp[5]&~15u) || std::uint64_t(s.gp[5])+20u > owner_.high ||
            (output & 15u) || overlaps(output,32u,sp-64u,64u) ||
            !owner_.unwatched(owner_.receipts,sp-64u,64u) || !owner_.unwatched(owner_.receipts,output,32u) ||
            !owner_.bank.try_write_extent(sp-64u,64u) || !owner_.bank.try_write_extent(output,32u)) {
            if (counts) ++counts->frame;
            return issue(context).target;
        }
        const auto lease = SourceRuntimeNativeWriteLease::for_call_boundary(owner_.bank,
            std::array{Range{sp-64u,64u},Range{output,32u}},owner_.serial,std::array{owner_.receipts});
        if (!lease) {
            if (counts) ++counts->frame;
            return issue(context).target;
        }
        // Resolve [vtable+18] only after the argument stores. Any other
        // target or overlapping operand resumes the original dispatcher
        // after the lease has gone out of scope, without a second push.
        const auto call = issue(context);
        if (call.target != 0x306760u) {
            if (counts) ++counts->target;
            return call.target;
        }
        const auto shape = s.gp[1];
        if (owner_.cursor != 0x2e5e9eu || s.gp[4] != sp-16u || call.output != output ||
            (call.transform & 15u) || (shape & 15u) || call.transform > 0xffffffc0u || shape > 0xffffffe0u ||
            overlaps(call.transform,64u,sp-64u,64u) || overlaps(shape,32u,sp-64u,64u) ||
            overlaps(call.transform,64u,output,32u) || overlaps(shape,32u,output,32u)) {
            if (counts) ++counts->frame;
            return call.target;
        }
        try {
            entry_(s,call);
        } catch (...) {
            if (counts) ++counts->faults;
            throw;
        }
        if (counts) ++counts->direct;
        return std::nullopt;
#else
        return issue(context).target;
#endif
    }
public:
    Scope(Owner owner, const Services &services, const World &world, Entry entry)
        : owner_(owner), services_(services), world_(world), entry_(entry) {
        Provider::current = reference() ? nullptr : &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_convex_bounds
