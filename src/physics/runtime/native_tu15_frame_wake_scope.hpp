#pragma once

#include "physics/runtime/native_tu15_frame_wake.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>
#include <cstring>

namespace halo2::native_frame_wake {
using FP = SourcePhysicsFactoryFloatingPoint;
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Entry = void (*)(State &, Input, FP);
void enter(State &, Input, FP);

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, faults{}, component{}, pose{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame wake: calls=%llu direct=%llu policy=%llu inputs=%llu faults=%llu component=%llu pose=%llu\n",
            calls, direct, policy, inputs, faults, component, pose);
    }
};
inline Counts *counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts totals;
    return &totals;
}
inline bool reference() {
    static const bool disabled = [] {
        for (const auto *name : {"HALO2_REFERENCE_FRAME_WAKE", "HALO2_REFERENCE_NATIVE_FRAME_TICK",
                "HALO2_REFERENCE_WAKE_TREE", "HALO2_VERIFY_WAKE_TREE", "HALO2_REFERENCE_WAKE_CHAIN",
                "HALO2_VERIFY_WAKE_CHAIN", "HALO2_REFERENCE_OBJECT_COMPONENT_TICK",
                "HALO2_REFERENCE_POSE_COMPLETION_C8B65", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                "HALO2_REFERENCE_SCALAR_VECTOR_READS", "HALO2_REFERENCE_INSTRUCTION_CALLBACKS",
                "HALO2_REFERENCE_LITERAL_INSTRUCTIONS", "HALO2_INSTRUCTION_CENSUS",
                "HALO2_CENSUS_NATIVE_BRIDGES"})
            if (std::getenv(name)) return true;
        return false;
    }();
    return disabled;
}

template<class World> class Scope {
    const Owner owner_;
    const Services &services_;
    const World &world_;
    const Entry entry_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, State &s, Word *cursor, Input input) {
        return static_cast<const Scope *>(p)->invoke(s, cursor, input);
    }};

    bool invoke(State &s, Word *cursor, Input input) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        if (input.site != component && input.site != pose) return false;
        auto *stats = counts();
        if (stats) ++stats->calls;
        const auto fp = native_motion_transfer::admit(world_, owner_, services_, s, cursor);
        if (!fp || *cursor != input.site || s.fp.top > 7 || (s.other_flags & 0x8d5u)) {
            if (stats) ++stats->policy;
            return false;
        }

        // The return word can have been replaced by a guard or observer.
        // Recheck it on an ordinary stack page before choosing the owner.
        // The real RET, saved-register reads and children still use the bank.
        const auto slot = s.gp[4];
        const auto *page = s.memory.direct_page(slot, 4);
        Word resume{};
        if (page && std::endian::native == std::endian::little)
            std::memcpy(&resume, page->bytes + (slot & 4095u), sizeof(resume));
        if (resume != input.site + 5u || input.handle != s.gp[0] || slot < owner_.low ||
            std::uint64_t(slot) + 4 > owner_.high || !owner_.unwatched(owner_.receipts, slot, 4)) {
            if (stats) ++stats->inputs;
            return false;
        }

        try {
            entry_(s, input, *fp);
        } catch (...) {
            if (stats) ++stats->faults;
            throw;
        }
        if (stats) {
            ++stats->direct;
            ++(input.site == component ? stats->component : stats->pose);
        }
        return true;
#else
        return false;
#endif
    }
public:
    Scope(Owner owner, const Services &services, const World &world, FP fp, Entry entry)
        : owner_(owner), services_(services), world_(world), entry_(entry) {
        Provider::current = entry && !reference() && (fp.x87_control_word & 63u) == 63u &&
            (fp.mxcsr & 0xffff1f80u) == 0x1f80u ? &provider_ : nullptr;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_wake
