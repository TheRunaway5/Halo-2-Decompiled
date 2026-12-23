#pragma once

#include "physics/runtime/native_tu15_frame_anim_channel_flags.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_anim_channel_flags {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame anim channel flags: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_ANIM_CHANNEL_FLAGS",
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
        const Word ch = req.gp[0];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 16u || (top & 3u) || top - 16u < owner_.low || top > owner_.high ||
            ch > 0xffffffffu - 0x83u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 16u, 16u) ||
            !owner_.unwatched(owner_.receipts, top - 16u, 16u) ||
            !owner_.bank.try_read_view(0x47c1b4u, 1u).has_value() ||
            !owner_.bank.try_read_view(0x46a330u, 4u).has_value() ||
            !owner_.bank.try_read_view(0x46a234u, 4u).has_value() ||
            !owner_.bank.try_read_view(ch, 0x84u).has_value() ||
            !owner_.bank.try_write_extent(ch + 0x12u, 2u) ||
            !owner_.unwatched(owner_.receipts, ch + 0x12u, 2u) ||
            !owner_.bank.try_write_extent(ch + 0x32u, 2u) ||
            !owner_.unwatched(owner_.receipts, ch + 0x32u, 2u) ||
            !owner_.bank.try_write_extent(ch + 0x6cu, 1u) ||
            !owner_.unwatched(owner_.receipts, ch + 0x6cu, 1u)) {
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
        s.gp[1] = r(s.memory, ch + 0x12u, 2);
        s.gp[2] = r(s.memory, ch + 0x32u, 2);
        s.push(0x1d3938u, s.gp[3]);
        s.set(3, r(s.memory, 0x47c1b4u, 1), 1, 0);
        s.push(0x1d393fu, s.gp[6]);
        s.gp[6] = s.flags.logic(s.gp[6] | 0xffffffffu, 4);
        s.flags.logic(s.reg(3, 1, 0), 1);
        bool to_8a = s.flags.zf;
        bool early_exit = false;
        if (!to_8a) {
            s.flags.minus(r(s.memory, ch + 0x20u, 4), s.gp[6], 4);
            to_8a = s.flags.zf;
        }
        if (!to_8a) {
            s.flags.minus(r(s.memory, ch + 0x26u, 2), s.reg(6, 2, 0), 2);
            to_8a = s.flags.zf;
        }
        if (!to_8a) {
            s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a330u, 4)));
            s.flags.scalar_compare(s.xmm[0], _mm_set_ss(f(r(s.memory, ch + 0x80u, 4))), false);
            if (!s.flags.cf && !s.flags.zf) to_8a = true;
        }
        if (!to_8a) {
            s.xmm[0] = _mm_set_ss(f(r(s.memory, ch + 0x80u, 4)));
            s.flags.scalar_compare(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x46a234u, 4))), false);
            if (s.flags.cf || s.flags.zf) early_exit = true;
        }
        if (!early_exit) {
            if (!to_8a) {
                s.gp[3] = r(s.memory, ch, 4);
                w(s.memory, s.observe, 0x1d3976u, ch + 0x6cu, 1,
                  s.flags.logic(r(s.memory, ch + 0x6cu, 1) | 0x20u, 1));
                s.gp[1] = s.flags.logic(s.gp[1] | 0x380u, 4);
                s.gp[2] = s.flags.logic(s.gp[2] & 0xfffffc7fu, 4);
                s.flags.minus(s.gp[3], s.gp[6], 4);
            } else {
                w(s.memory, s.observe, 0x1d398au, ch + 0x6cu, 1,
                  s.flags.logic(r(s.memory, ch + 0x6cu, 1) & 0xdfu, 1));
                s.push(0x1d398eu, s.gp[7]);
                s.gp[7] = r(s.memory, ch, 4);
                s.gp[1] = s.flags.logic(s.gp[1] & 0xfffffc7fu, 4);
                s.gp[2] = s.flags.logic(s.gp[2] | 0x380u, 4);
                s.flags.minus(s.gp[7], s.gp[6], 4);
                s.gp[7] = s.pop();
            }
            if (!s.flags.zf) {
                s.flags.minus(r(s.memory, ch + 6u, 2), s.reg(6, 2, 0), 2);
                if (!s.flags.zf) w(s.memory, s.observe, 0x1d39a8u, ch + 0x12u, 2, s.reg(1, 2, 0));
            }
            s.flags.minus(r(s.memory, ch + 0x20u, 4), s.gp[6], 4);
            if (!s.flags.zf) {
                s.flags.minus(r(s.memory, ch + 0x26u, 2), s.reg(6, 2, 0), 2);
                if (!s.flags.zf) w(s.memory, s.observe, 0x1d39b7u, ch + 0x32u, 2, s.reg(2, 2, 0));
            }
        }
        s.gp[6] = s.pop();
        s.gp[3] = s.pop();
        s.pop();
        owner_.cursor = 0x1d39bdu;
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        return true;
#else
        (void)s; (void)req;
        return false;
#endif
    }
public:
    Scope(Owner owner, const Services &live, const World &world)
        : owner_(owner), live_(live), world_(world) {
        if (!reference()) Provider::current = &provider_;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};
} // namespace halo2::native_frame_anim_channel_flags
