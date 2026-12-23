#pragma once
#include "physics/runtime/native_tu15_frame_moving_shape_types.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/native_tu15_frame_contact_key_scope.hpp"
#include <cstdio>

namespace halo2::native_frame_moving_shape_types {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, first{}, second{}, refresh{};
    ~Counts() {
        if (calls) std::fprintf(stderr, "Native frame moving shape types: calls=%llu direct=%llu policy=%llu "
            "inputs=%llu first=%llu second=%llu refresh=%llu\n", calls, direct, policy, inputs, first, second, refresh);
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
        for (const auto *name : {"HALO2_REFERENCE_FRAME_MOVING_SHAPE_TYPES", "HALO2_REFERENCE_MOVING_SHAPE_FRAME",
                "HALO2_REFERENCE_PHYSICS_WORLD_LEAVES", "HALO2_VERIFY_PHYSICS_WORLD_LEAVES",
                "HALO2_REFERENCE_OBJECT_QUERIES", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                "HALO2_REFERENCE_SCALAR_VECTOR_READS", "HALO2_REFERENCE_SCALAR_STACK_POPS",
                "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_EMPTY_FP_TRANSFER",
                "HALO2_CENSUS_NATIVE_BRIDGES"})
            if (std::getenv(name)) return true;
        return native_motion_transfer::reference();
    }();
    return disabled;
}

template<class World> class Scope {
    const Owner owner_;
    const Services &services_;
    const World &world_;
    const Word slot_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *self, State &s, Word site) {
        return static_cast<const Scope *>(self)->invoke(s, site);
    }, [](const void *self, const State &parent, State &s, Word *cursor) {
        const auto &root = *static_cast<const Scope *>(self);
        // Relative to 2E5320's aligned frame, the getType slot is -74h.
        // 2E5650 enters 2F8B60 at -84h. The latter aligns to -90h, reserves
        // 224h, saves three registers and pushes seven arguments and a PC.
        // The resulting -2E0h slot must still belong to this exact parent.
        if (root.slot_ < 0x26cu || parent.gp[4] != root.slot_ - 0x26cu ||
            parent.gp[4] < root.owner_.low || &s == &parent ||
            cursor != &root.owner_.cursor || *cursor != 0x1dd77au) return false;
        return native_frame_contact_key::Scope<World>::moving(
            root.owner_, root.services_, root.world_, parent, s, cursor);
    }};

    bool invoke(State &s, Word site) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        auto *stats = counts();
        if (stats) ++stats->calls;
        auto *cursor = s.services.instruction_cursor.position;
        if (!native_motion_transfer::admit<World, 2>(world_, owner_, services_, s, cursor) ||
            *cursor != site || s.fp.top > 7 || (s.other_flags & 0x8d5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        // RET discards its word. A plain page at the exact call slot
        // excludes adapters, cross-page reads and a missing return word.
        const auto *page = s.memory.direct_page(slot_, 4);
        if (s.gp[4] != slot_ || !page || !owner_.unwatched(owner_.receipts, slot_, 4)) {
            if (stats) ++stats->inputs;
            return false;
        }
        const auto *ptr = page->bytes + (slot_ & 4095u);
        const auto pc = std::as_bytes(std::span(cursor, 1));
        const std::less<const std::byte *> before;
        if (before(ptr, pc.data() + pc.size()) && before(pc.data(), ptr + 4)) {
            if (stats) ++stats->inputs;
            return false;
        }
        // A9520 is the World MOV EAX,23 / RET. Its required-owner ABI
        // refreshes TOP and sticky exceptions without touching the lanes.
        s.fp.status = s.fp.word();
        *cursor = 0xa9520u;
        s.gp[0] = 23;
        *cursor = 0xa9525u;
        s.gp[4] = slot_ + 4;
        if (stats) {
            ++stats->direct;
            stats->first += site == 0x2e537bu;
            stats->second += site == 0x2e5497u;
            stats->refresh += site == 0x2e55ffu;
        }
        return true;
#else
        (void)s; (void)site;
        return false;
#endif
    }
public:
    // 2E5320 saves EBP, aligns down, reserves 64h and saves three
    // registers. All three queries use this slot, including after the
    // preceding 2E4550 child has removed its two arguments on RET 8.
    Scope(Owner owner, const Services &services, const World &world,
          SourcePhysicsFactoryFloatingPoint fp, Word entry_sp)
        : owner_(owner), services_(services), world_(world), slot_(((entry_sp - 4u) & ~15u) - 0x74u) {
        Provider::current = !previous_ && !reference() && world.execution_depth == 2 &&
            !(entry_sp & 3u) && entry_sp >= 0x84u && slot_ >= owner.low &&
            std::uint64_t(entry_sp) + 20 <= owner.high && (fp.x87_control_word & 63u) == 63u &&
            (fp.mxcsr & 0xffff1f80u) == 0x1f80u ? &provider_ : nullptr;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};
} // namespace halo2::native_frame_moving_shape_types
