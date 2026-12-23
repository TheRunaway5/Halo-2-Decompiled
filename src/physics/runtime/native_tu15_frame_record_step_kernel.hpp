#pragma once
#include "physics/runtime/native_tu15_frame_record_step.hpp"
#include "physics/runtime/native_tu15_frame_live_state.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <cstdio>

namespace halo2::native_frame_record_step {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

inline bool reference() {
    static const bool value = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_RECORD_STEP",
             "HALO2_REFERENCE_FIRST_PERSON_MODEL_PREPARATION", "HALO2_VERIFY_FIRST_PERSON_MODEL_PREPARATION",
             "HALO2_REFERENCE_FIRST_PERSON_UNIT", "HALO2_VERIFY_FIRST_PERSON_UNIT",
             "HALO2_REFERENCE_FRAME_FIRST_PERSON_MODELS",
             "HALO2_REFERENCE_SANDBOX_OBJECT_ATTACHMENT", "HALO2_VERIFY_SANDBOX_OBJECT_ATTACHMENT",
             "HALO2_REFERENCE_RECORD_ITERATOR_START", "HALO2_VERIFY_RECORD_ITERATOR_START",
             "HALO2_REFERENCE_RECORD_ITERATOR", "HALO2_VERIFY_RECORD_ITERATOR",
             "HALO2_REFERENCE_RECORD_SEARCH", "HALO2_REFERENCE_FRAME_SEARCH",
             "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
             "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SCALAR_STACK_POPS",
             "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (const auto *p = std::getenv(key); p && *p) return true;
        return native_motion_transfer::reference();
    }();
    return value;
}
struct Counts {
    unsigned long long calls{}, direct{}, records{}, exhausted{}, policy{}, frame{}, faults{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native record step: calls=%llu direct=%llu records=%llu exhausted=%llu policy=%llu frame=%llu faults=%llu\n",
            calls, direct, records, exhausted, policy, frame, faults);
    }
};
inline Counts *metrics() {
    static const bool active = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!active) return nullptr;
    thread_local Counts counts;
    return &counts;
}

// The sandbox and LiveSupport units have distinct derived state types.
// Run LiveSupport's actual 1E5250 so every stage jump, 1E5810 fallback,
// iterator store and fault remains at the original instruction.
template<class Live, class Run> void deliver(State &parent, Run run) {
    Live live{parent.memory, parent.observe, parent.services, parent.image};
    native_frame_tick::copy_live_state(live, parent);
    try {
        run(live);
    } catch (...) {
        native_frame_tick::copy_live_state(parent, live);
        throw;
    }
    native_frame_tick::copy_live_state(parent, live);
}

template<class World> class Scope final {
    const Owner owner_;
    const Services &services_;
    const World &world_;
    const Entry entry_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *ctx, State &s, Word *pc) {
        return static_cast<const Scope *>(ctx)->invoke(s, pc);
    }};

    bool invoke(State &s, Word *cursor) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        auto *counts = metrics();
        if (counts) ++counts->calls;
        if (!entry_ || !native_motion_transfer::admit(world_, owner_, services_, s, cursor) ||
            *cursor != 0x1d3fb6u || s.fp.top || (s.other_flags & 0x400u)) {
            if (counts) ++counts->policy;
            return false;
        }
        // 16B4E8 owns the iterator at EBP-2C. At 1E5250 ESP is EBP-B0.
        // Three saved words and the deepest 1E5810 need 44 bytes below
        // ESP. The two key fields remain live and are never forwarded.
        const auto top = s.gp[4];
        const auto iterator = s.gp[6];
        using Range = SourceRuntimeNativeWriteRange;
        // This is an admission check only. No raw view or deferred write
        // crosses the call. Release before 1E5810, which must acquire its
        // own search window or perform every ordinary checked access.
        if ((top & 3u) || top < 44u || top - 44u < owner_.low ||
            std::uint64_t(top) + 0xb0u > owner_.high ||
            s.gp[5] != top + 0xb0u || iterator != s.gp[5] - 0x2cu ||
            !owner_.unwatched(owner_.receipts, top - 44u, 44u) ||
            !owner_.unwatched(owner_.receipts, iterator, 12u) ||
            !SourceRuntimeNativeWriteLease::for_call_boundary(owner_.bank,
                std::array{Range{top - 44u,44u}, Range{iterator,12u}},
                owner_.serial, std::array{owner_.receipts})) {
            if (counts) ++counts->frame;
            return false;
        }
        try {
            entry_(s);
        } catch (...) {
            if (counts) ++counts->faults;
            throw;
        }
        if (counts) {
            ++counts->direct;
            if (s.gp[0] & 0xffu) ++counts->records;
            else ++counts->exhausted;
        }
        return true;
#else
        return false;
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
} // namespace halo2::native_frame_record_step
