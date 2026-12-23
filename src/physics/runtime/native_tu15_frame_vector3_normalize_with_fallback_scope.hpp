#pragma once

#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_frame_vector3_normalize_with_fallback.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_vector3_normalize_with_fallback {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame vector3 normalize with fallback: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_VECTOR3_NORMALIZE_WITH_FALLBACK",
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
        const Word vec = req.gp[0];
        const Word fb = req.gp[1];
        if (!native_motion_transfer::admit_depths_upto<World, 3>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high ||
            vec > 0xffffffffu - 11u || fb > 0xffffffffu - 11u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 8u, 8u) ||
            !owner_.unwatched(owner_.receipts, top - 8u, 8u) ||
            !owner_.bank.try_read_view(vec, 12u) ||
            !owner_.bank.try_write_extent(vec, 12u) ||
            !owner_.unwatched(owner_.receipts, vec, 12u) ||
            !owner_.bank.try_read_view(fb, 12u) ||
            !owner_.bank.try_read_view(0x46a0ecu, 4u) ||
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
        s.push(0x122b60u, s.reg(1, 4, 0));
        s.fp.push(ext(f(r(s.memory, 0x8u + s.gp[0], 4))));
        s.fp.push(ext(f(r(s.memory, 0x4u + s.gp[0], 4))));
        s.fp.push(ext(f(r(s.memory, s.gp[0], 4))));
        s.fp.push(s.fp.st(0));
        s.fp.st(0) = mul(s.fp.st(0), s.fp.st(1));
        s.fp.push(s.fp.st(2));
        s.fp.st(0) = mul(s.fp.st(0), s.fp.st(3));
        s.fp.st(1) = add(s.fp.st(1), s.fp.st(0));
        s.fp.pop();
        s.fp.push(s.fp.st(3));
        s.fp.st(0) = mul(s.fp.st(0), s.fp.st(4));
        s.fp.st(1) = add(s.fp.st(1), s.fp.st(0));
        s.fp.pop();
        s.fp.st(0) = native_tu15_x87::root(s.fp.st(0));
        s.fp.st(3) = s.fp.st(0);
        s.fp.pop();
        s.fp.pop();
        s.fp.pop();
        w(s.memory, s.observe, 0x122b81u, s.gp[4], 4, u(spill(s.fp.st(0))));
        s.fp.st(0) = std::fabs(s.fp.st(0));
        s.fp.push(ext(f(r(s.memory, 0x46a0ecu, 4))));
        s.compare_and_pop(s.fp.st(1));
        s.fp.pop();
        Word exit_pc;
        if (s.flags.cf || s.flags.zf) {
            s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4], 4)));
            s.xmm[2] = _mm_set_ss(f(r(s.memory, s.gp[0], 4)));
            s.xmm[1] = _mm_div_ss(s.xmm[1], s.xmm[0]);
            s.xmm[2] = _mm_mul_ss(s.xmm[2], s.xmm[1]);
            w(s.memory, s.observe, 0x122babu, s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[2])));
            s.xmm[2] = s.xmm[1];
            s.xmm[2] = _mm_mul_ss(s.xmm[2], _mm_set_ss(f(r(s.memory, 0x4u + s.gp[0], 4))));
            s.xmm[1] = _mm_mul_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, 0x8u + s.gp[0], 4))));
            w(s.memory, s.observe, 0x122bbcu, 0x4u + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[2])));
            w(s.memory, s.observe, 0x122bc1u, 0x8u + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[1])));
            s.set(1, s.pop(), 4, 0);
            exit_pc = 0x122bc7u;
        } else {
            s.set(2, r(s.memory, s.gp[1], 4), 4, 0);
            s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
            w(s.memory, s.observe, 0x122bcdu, s.gp[0], 4, s.reg(2, 4, 0));
            s.set(2, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
            w(s.memory, s.observe, 0x122bd2u, 0x4u + s.gp[0], 4, s.reg(2, 4, 0));
            s.set(1, r(s.memory, 0x8u + s.gp[1], 4), 4, 0);
            w(s.memory, s.observe, 0x122bd8u, 0x8u + s.gp[0], 4, s.reg(1, 4, 0));
            s.set(1, s.pop(), 4, 0);
            exit_pc = 0x122bdcu;
        }
        s.pop();
        owner_.cursor = exit_pc;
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
} // namespace halo2::native_frame_vector3_normalize_with_fallback
