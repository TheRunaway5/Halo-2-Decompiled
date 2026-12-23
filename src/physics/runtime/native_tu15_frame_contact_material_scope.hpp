#pragma once
#include "physics/runtime/native_tu15_frame_contact_material.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/native_tu15_object_queries_frame.hpp"
#include <cstdio>

namespace halo2::native_frame_contact_material {
struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, instance{}, global{}, defaults{}, stopped{};
    ~Counts() {
        if (calls) std::fprintf(stderr, "Native contact material: calls=%llu direct=%llu policy=%llu "
            "inputs=%llu instance=%llu global=%llu defaults=%llu stopped=%llu\n",
            calls, direct, policy, inputs, instance, global, defaults, stopped);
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
        for (const auto *key : {"HALO2_REFERENCE_FRAME_CONTACT_MATERIAL", "HALO2_REFERENCE_NATIVE_FRAME_TICK",
             "HALO2_REFERENCE_PHYSICS_CAPSULE_SWEEP", "HALO2_VERIFY_PHYSICS_CAPSULE_SWEEP",
             "HALO2_REFERENCE_OBJECT_QUERIES", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
             "HALO2_REFERENCE_SCALAR_VECTOR_READS", "HALO2_REFERENCE_INSTRUCTION_CALLBACKS",
             "HALO2_REFERENCE_LITERAL_INSTRUCTIONS", "HALO2_INSTRUCTION_CENSUS", "HALO2_CENSUS_NATIVE_BRIDGES"})
            if (std::getenv(key)) return true;
        return false;
    }();
    return disabled;
}

template<class World> class Scope {
    const native_frame_tick::Owner owner_;
    const SourcePhysicsWorldRuntimeServices &services_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, State &s, Word *cursor) {
        return static_cast<const Scope *>(p)->invoke(s, cursor);
    }};

    bool stack(const State &s) const {
        // 185578 uses caller ESP+14. After the CALL push this is SP+18.
        // The child saves ESI at SP-4, returns through SP, and changes
        // exactly two bytes at SP+18. Keep both physical stores and POPs.
        const Word sp = s.gp[4];
        if (sp < 4 || sp - 4 < owner_.low || std::uint64_t(sp) + 26 > owner_.high ||
            s.gp[0] != sp + 24 || s.gp[2] != s.gp[3] ||
            !owner_.unwatched(owner_.receipts, sp - 4, 8) ||
            !owner_.unwatched(owner_.receipts, sp + 24, 2)) return false;
        const auto *page = s.memory.direct_page(sp - 4, 30);
        if (!page || !page->writable) return false;
        const auto *slot = page->bytes + ((sp - 4) & 4095u);
        const auto pc = std::as_bytes(std::span(&owner_.cursor, 1));
        const std::less<const std::byte *> before;
        return !(before(slot, pc.data() + pc.size()) && before(pc.data(), slot + 30));
    }
    bool invoke(State &s, Word *cursor) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = counts();
        if (stats) ++stats->calls;
        if (!native_motion_transfer::admit(world_, owner_, services_, s, cursor) ||
            *cursor != 0x18557eu || s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!stack(s)) {
            if (stats) ++stats->inputs;
            return false;
        }
        const std::array ranges{SourceRuntimeNativeWriteRange{s.gp[4] - 4, 4},
                                SourceRuntimeNativeWriteRange{s.gp[0], 2}};
        const auto lease = SourceRuntimeNativeWriteLease::for_guarded_stores(
            owner_.bank, ranges, owner_.serial, {&owner_.receipts, 1});
        if (!lease) {
            if (stats) ++stats->inputs;
            return false;
        }

        // World normally imports and exports TOP and sticky status across
        // this integer-only query. No table or result is sampled in advance.
        // Delta zero selects the TU1.5 PCs that World uses for this call.
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        try {
            native_object_queries::Query<State, 0>{{s}}.material();
        } catch (...) {
            s.fp.status = s.fp.word();
            if (stats) ++stats->stopped;
            throw;
        }
        s.fp.status = s.fp.word();
        if (stats) {
            if (*cursor == 0x1f6706u) ++stats->instance;
            else if (*cursor == 0x1f6729u) ++stats->global;
            else if (*cursor == 0x1f672eu) ++stats->defaults;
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
        Provider::current = !reference() && (fp.x87_control_word & 63u) == 63u &&
            (fp.mxcsr & 0xffff1f80u) == 0x1f80u ? &provider_ : nullptr;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_contact_material
