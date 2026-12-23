#pragma once

#include "physics/runtime/native_tu15_frame_anim_slot_triple_reset.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_anim_slot_triple_reset {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame anim slot triple reset: calls=%llu direct=%llu policy=%llu\n",
            calls, direct, policy);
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
        for (const auto *key : {
                "HALO2_REFERENCE_FRAME_ANIM_SLOT_TRIPLE_RESET",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_WRITE_DISPATCH",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SCALAR_STACK_POPS",
                "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SCOPED_ACCESS",
                "HALO2_REFERENCE_EMPTY_FP_TRANSFER", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                "HALO2_REFERENCE_DIRECT_WRITE_FUSION", "HALO2_REFERENCE_WARM_SCALAR_STORE",
                "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference();
    }();
    return disabled;
}

template<class World> class Scope {
    const Owner owner_;
    const Services &live_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, State &s, Request r) {
        return static_cast<const Scope *>(p)->invoke(s, r);
    }};
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word dst = req.gp[0];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 4u || (top & 3u) || top - 4u < owner_.low || top > owner_.high ||
            dst > 0xffffffffu - 0x50u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 4u, 4u) ||
            !owner_.unwatched(owner_.receipts, top - 4u, 4u) ||
            !owner_.bank.try_write_extent(dst, 0x51u) ||
            !owner_.unwatched(owner_.receipts, dst, 0x51u)) {
            if (stats) ++stats->policy;
            return false;
        }
        using namespace physics_step_detail;
        s.gp = req.gp;
        s.flags.cf = req.flags.cf;
        s.flags.pf = req.flags.pf;
        s.flags.af = req.flags.af;
        s.flags.zf = req.flags.zf;
        s.flags.sf = req.flags.sf;
        s.flags.of = req.flags.of;
        owner_.cursor = req.site;
        s.push(req.site, req.resume);
        s.set(0, s.flags.plus(s.reg(0, 4, 0), 0x60u, 4), 4, 0);
        s.set(2, 3u, 4, 0);
        s.set(1, s.flags.logic(s.reg(1, 4, 0) | 0xffffffffu, 4), 4, 0);
        do {
            s.set(0, s.flags.minus(s.reg(0, 4, 0), 0x20u, 4), 4, 0);
            s.set(2, s.flags.increment(s.reg(2, 4, 0), 4, true), 4, 0);
            w(s.memory, s.observe, 0x1d3364u, s.gp[0], 4, s.reg(1, 4, 0));
            w(s.memory, s.observe, 0x1d3366u, 0x4u + s.gp[0], 2, s.reg(1, 2, 0));
            w(s.memory, s.observe, 0x1d336au, 0x6u + s.gp[0], 2, s.reg(1, 2, 0));
            w(s.memory, s.observe, 0x1d336eu, 0x8u + s.gp[0], 4, s.reg(1, 4, 0));
            w(s.memory, s.observe, 0x1d3371u, 0x10u + s.gp[0], 1, 0u);
        } while (!s.flags.zf);
        s.pop();
        owner_.cursor = 0x1d3377u;
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        return true;
#else
        (void)s; (void)req; return false;
#endif
    }
public:
    Scope(Owner owner, const Services &live, const World &world)
        : owner_(owner), live_(live), world_(world) {
        Provider::current = previous_ ? previous_ : (reference() ? nullptr : &provider_);
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_anim_slot_triple_reset
