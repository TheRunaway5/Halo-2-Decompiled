#pragma once

#include "physics/runtime/native_tu15_frame_fixed_queries.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/native_tu15_object_queries_frame.hpp"
#include <cstdio>

namespace halo2::native_frame_fixed_queries {
struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{};
    unsigned long long clamp{}, acceleration{}, kind{}, lights{}, motion{}, particle{};
    ~Counts() {
        if (calls) std::fprintf(stderr, "Native frame fixed queries: calls=%llu direct=%llu policy=%llu "
            "inputs=%llu clamp=%llu acceleration=%llu kind=%llu lights=%llu motion=%llu particle=%llu\n",
            calls, direct, policy, inputs, clamp, acceleration, kind, lights, motion, particle);
    }
};
inline Counts *counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts totals;
    return &totals;
}

// Only these observed targets cross the required owner at these sites.
// A different vtable can name a local routine in the caller's own unit.
using Counter = unsigned long long Counts::*;
constexpr Counter route(Word site, Word target) {
    const bool motion = target == 0x2e8cf0u || target == 0x31dd70u;
    switch (site) {
    case 0x1d705eu: return motion || target == 0x31ede0u ? &Counts::clamp : nullptr;
    case 0x1d721cu: return motion ? &Counts::acceleration : nullptr;
    case 0x1d9f87u: return motion || target == 0x31ede0u ? &Counts::kind : nullptr;
    case 0x11826cu: return target == 0x31edf0u ? &Counts::lights : nullptr;
    case 0x1d8ec2u: return motion ? &Counts::motion : nullptr;
    case 0x25126eu: return target == 0x1cb030u ? &Counts::particle : nullptr;
    default: return nullptr;
    }
}

inline bool reference() {
    static const bool disabled = std::getenv("HALO2_REFERENCE_FRAME_FIXED_QUERIES") ||
        std::getenv("HALO2_REFERENCE_OBJECT_QUERIES") || std::getenv("HALO2_REFERENCE_NATIVE_FRAME_TICK") ||
        std::getenv("HALO2_REFERENCE_SOURCE_CALL_WORD_STORES") || std::getenv("HALO2_REFERENCE_SCALAR_VECTOR_READS") ||
        std::getenv("HALO2_REFERENCE_INSTRUCTION_CALLBACKS") || std::getenv("HALO2_REFERENCE_LITERAL_INSTRUCTIONS") ||
        std::getenv("HALO2_INSTRUCTION_CENSUS") || std::getenv("HALO2_CENSUS_NATIVE_BRIDGES");
    return disabled;
}

template<class World> class Scope {
    const native_frame_tick::Owner owner_;
    const SourcePhysicsWorldRuntimeServices &services_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, State &s, Word *cursor, Word site, Word target) {
        return static_cast<const Scope *>(p)->invoke(s, cursor, site, target);
    }};

    bool invoke(State &s, Word *cursor, Word site, Word target) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        const auto branch = route(site, target);
        const auto value = native_object_queries::result_for(target);
        if (!branch || !value) return false;
        auto *stats = counts();
        if (stats) ++stats->calls;
        if (!native_motion_transfer::admit(world_, owner_, services_, s, cursor) ||
            *cursor != site || s.fp.top > 7 || (s.other_flags & 0x8d5u)) {
            if (stats) ++stats->policy;
            return false;
        }

        // The caller has already performed the checked PUSH. Even if that
        // write aliased the vtable, this invocation keeps the selected method.
        // Plain RET discards the word. Only a complete ordinary page proves
        // the read cannot fault, cross an adapter or invoke an observer.
        const Word slot = s.gp[4];
        if (slot < owner_.low || std::uint64_t(slot) + 4 > owner_.high ||
            !owner_.unwatched(owner_.receipts, slot, 4)) {
            if (stats) ++stats->inputs;
            return false;
        }
        const auto *page = s.memory.direct_page(slot, 4);
        if (!page) {
            if (stats) ++stats->inputs;
            return false;
        }
        const auto *address = page->bytes + (slot & 4095u);
        const auto pc = std::as_bytes(std::span(cursor, 1));
        const std::less<const std::byte *> before;
        if (before(address, pc.data() + pc.size()) && before(pc.data(), address + 4)) {
            if (stats) ++stats->inputs;
            return false;
        }

        // Match the ABI's TOP and sticky status refresh. Neither MOV/OR
        // nor RET changes the hardware FP controls, lanes or exceptions.
        s.fp.status = s.fp.word();
        native_object_queries::fixed_register_result(s, target, value);
        s.gp[4] += 4;
        if (stats) {
            ++stats->direct;
            ++(stats->*branch);
        }
        return true;
#else
        return false;
#endif
    }
public:
    Scope(const native_frame_tick::Owner &owner, const SourcePhysicsWorldRuntimeServices &services,
          const World &world, SourcePhysicsFactoryFloatingPoint fp)
        : owner_(owner), services_(services), world_(world) {
        // The ordinary required_result also validates the World controls
        // before importing the caller's current controls.
        Provider::current = !reference() && (fp.x87_control_word & 63u) == 63u &&
            (fp.mxcsr & 0xffff1f80u) == 0x1f80u ? &provider_ : nullptr;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_fixed_queries
