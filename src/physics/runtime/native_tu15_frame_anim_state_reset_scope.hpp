#pragma once

#include "physics/runtime/native_tu15_frame_anim_state_reset.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_anim_state_reset {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame anim state reset: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_ANIM_STATE_RESET",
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
        const Word dst = req.gp[1];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 4u || (top & 3u) || top - 4u < owner_.low || top > owner_.high ||
            dst > 0xffffffffu - 0x1fu ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 4u, 4u) ||
            !owner_.unwatched(owner_.receipts, top - 4u, 4u) ||
            !owner_.bank.try_write_extent(dst, 0x20u) ||
            !owner_.unwatched(owner_.receipts, dst, 0x20u) ||
            !owner_.bank.try_read_view(0x46a0d0u, 4u)) {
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
        s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
        s.set(0, s.reg(1, 4, 0), 4, 0);
        s.set(1, s.flags.logic(s.reg(1, 4, 0) | 0xffffffffu, 4), 4, 0);
        w(s.memory, s.observe, 0x1ce5d8u, 0x4u + s.gp[0], 2, s.reg(1, 2, 0));
        w(s.memory, s.observe, 0x1ce5dcu, 0x6u + s.gp[0], 2, s.reg(1, 2, 0));
        s.set(2, s.flags.logic(0u, 4), 4, 0);
        w(s.memory, s.observe, 0x1ce5e2u, s.gp[0], 4, s.reg(1, 4, 0));
        w(s.memory, s.observe, 0x1ce5e4u, 0x4u + s.gp[0], 2, s.reg(1, 2, 0));
        w(s.memory, s.observe, 0x1ce5e8u, 0x6u + s.gp[0], 2, s.reg(1, 2, 0));
        w(s.memory, s.observe, 0x1ce5ecu, 0x1cu + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[0])));
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
        w(s.memory, s.observe, 0x1ce5f9u, 0x10u + s.gp[0], 1, s.reg(2, 1, 0));
        w(s.memory, s.observe, 0x1ce5fcu, 0x11u + s.gp[0], 1, s.reg(2, 1, 0));
        w(s.memory, s.observe, 0x1ce5ffu, 0x12u + s.gp[0], 2, s.reg(2, 2, 0));
        w(s.memory, s.observe, 0x1ce603u, 0x18u + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[0])));
        w(s.memory, s.observe, 0x1ce608u, 0x14u + s.gp[0], 2, s.reg(2, 2, 0));
        w(s.memory, s.observe, 0x1ce60cu, 0x16u + s.gp[0], 2, s.reg(2, 2, 0));
        w(s.memory, s.observe, 0x1ce610u, 0x8u + s.gp[0], 4, s.reg(1, 4, 0));
        w(s.memory, s.observe, 0x1ce613u, 0xeu + s.gp[0], 2, s.reg(1, 2, 0));
        w(s.memory, s.observe, 0x1ce617u, 0xcu + s.gp[0], 1, s.reg(1, 1, 0));
        w(s.memory, s.observe, 0x1ce61au, 0xdu + s.gp[0], 1, s.reg(1, 1, 0));
        s.pop();
        owner_.cursor = 0x1ce61du;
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
} // namespace halo2::native_frame_anim_state_reset
