#pragma once

#include "physics/runtime/native_tu15_frame_effect_datum.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "gameplay/weapons/native_tu15_effect_datum_allocate.hpp"
#include <cstdio>

namespace halo2::native_frame_effect_datum {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, stack{}, stopped{};
    unsigned long long particles{}, emitters{}, parts{}, elements{}, locations{};
    ~Counts() {
        if (calls) std::fprintf(stderr, "Native effect datum calls: calls=%llu direct=%llu policy=%llu "
            "stack=%llu stopped=%llu particles=%llu emitters=%llu parts=%llu elements=%llu locations=%llu\n",
            calls, direct, policy, stack, stopped, particles, emitters, parts, elements, locations);
    }
};

inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}
inline bool reference() {
    static const bool disabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_EFFECT_DATUM", "HALO2_REFERENCE_NATIVE_FRAME_TICK",
             "HALO2_REFERENCE_EFFECT_DATUM_ALLOCATE", "HALO2_REFERENCE_PARTICLE_BIRTH_PREFIX",
             "HALO2_REFERENCE_PARTICLE_LOCATION_EMITTERS", "HALO2_REFERENCE_EFFECT_RUNTIME",
             "HALO2_REFERENCE_PHYSICS_WORLD_LEAVES", "HALO2_VERIFY_PHYSICS_WORLD_LEAVES",
             "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
             "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SCALAR_STACK_POPS",
             "HALO2_REFERENCE_INSTRUCTION_CALLBACKS", "HALO2_REFERENCE_LITERAL_INSTRUCTIONS",
             "HALO2_LIVE_DISPATCH_STATS", "HALO2_INSTRUCTION_CENSUS", "HALO2_CENSUS_NATIVE_BRIDGES"})
            if (std::getenv(key)) return true;
        return false;
    }();
    return disabled;
}

constexpr auto caller(Word site) -> unsigned long long Counts::* {
    switch (site) {
    case 0x250cb0: return &Counts::particles;
    case 0x251e73: return &Counts::emitters;
    case 0x251937: return &Counts::parts;
    case 0x176ec8: return &Counts::elements;
    case 0x17b45e: return &Counts::locations;
    default: return nullptr;
    }
}

template<class World> class Scope {
    const Owner owner_;
    const Services &services_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *self, State &s, Request q) {
        return static_cast<const Scope *>(self)->invoke(s, q);
    }};

    bool posted(Word sp, Word site) const {
        if (sp < 16 || sp - 16 < owner_.low || std::uint64_t(sp) + 4 > owner_.high ||
            !owner_.unwatched(owner_.receipts, sp - 16, 20)) return false;
        const auto *page = owner_.bank.direct_page(sp, 4);
        if (!page) return false;
        Word next;
        std::memcpy(&next, page->bytes + (sp & 4095u), sizeof(next));
        return next == site + 5;
    }
    std::optional<Word> invoke(State &s, Request q) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *c = metrics();
        if (c) ++c->calls;
        const auto count = caller(q.site);
        if (!count || owner_.cursor != q.site || s.gp[2] != q.pool ||
            !native_motion_transfer::admit(world_, owner_, services_, s, &owner_.cursor) ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u) ||
            !native_effect_slot_scan_detail::admitted_protocol(services_, s.observe)) {
            if (c) ++c->policy;
            return {};
        }
        if (!posted(s.gp[4], q.site)) {
            if (c) ++c->stack;
            return {};
        }
        // The allocator writes arbitrary pool, bitmap and record addresses.
        // Retain its memory callbacks, including every saved-register and
        // return read. A callback can change host FP state or stop the child.
        auto frame = s.save();
        frame.gp[2] = q.pool;
        if (c) { ++c->direct; ++(c->*count); }
        try {
            if (!native_effect_datum_allocate_detail::try_native<true>(s.memory, frame.gp, frame.eflags,
                                                                 services_, s.observe)) {
                if (c) { --c->direct; --(c->*count); ++c->policy; }
                return {};
            }
        } catch (...) {
            if (c) ++c->stopped;
            s.load(frame);
            throw;
        }
        s.load(frame);
        return frame.gp[0];
#else
        return {};
#endif
    }
public:
    Scope(Owner owner, const Services &services, const World &world, SourcePhysicsFactoryFloatingPoint fp)
        : owner_(owner), services_(services), world_(world) {
        Provider::current = !previous_ && !reference() && (fp.x87_control_word & 63u) == 63u &&
            (fp.mxcsr & 0xffff1f80u) == 0x1f80u ? &provider_ : nullptr;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_effect_datum
