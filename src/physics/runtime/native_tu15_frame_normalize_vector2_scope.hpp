#pragma once

#include "physics/runtime/native_tu15_frame_normalize_vector2.hpp"
#include "physics/runtime/native_tu15_live_support_systems.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_normalize_vector2 {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame normalize vector2: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_NORMALIZE_VECTOR2", "HALO2_REFERENCE_NORMALIZE_VECTOR2",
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
        // MCC AI-frame intercept at 0x2a4686u must never be bypassed.
        if (req.site == 0x2a4686u ||
            !native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high ||
            vec > 0xffffffffu - 7u ||
            s.fp.top > 7 || s.fp.count != 0 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 8u, 8u) ||
            !owner_.bank.try_write_extent(vec, 8u) ||
            !owner_.bank.try_read_view(0x46a0d0u, 4u) ||
            !owner_.bank.try_read_view(0x46a0ecu, 4u)) {
            if (stats) ++stats->policy;
            return false;
        }
        s.gp = req.gp;
        s.flags.cf = req.flags.cf;
        s.flags.pf = req.flags.pf;
        s.flags.af = req.flags.af;
        s.flags.zf = req.flags.zf;
        s.flags.sf = req.flags.sf;
        s.flags.of = req.flags.of;
        owner_.cursor = req.site;
        s.push(req.site, req.resume);
        using physics_step_detail::add;
        using physics_step_detail::ext;
        using physics_step_detail::f;
        using physics_step_detail::mul;
        using physics_step_detail::r;
        using physics_step_detail::u;
        using physics_step_detail::w;
        s.push(0x2b3e0u, s.gp[1]);
        s.fp.push(ext(f(r(s.memory, vec + 4u, 4))));
        s.fp.status &= ~0x200u;
        s.fp.push(ext(f(r(s.memory, vec, 4))));
        s.fp.status &= ~0x200u;
        s.fp.push(s.fp.st(0));
        s.fp.status &= ~0x200u;
        s.fp.st(0) = mul(s.fp.st(0), s.fp.st(1));
        s.fp.push(s.fp.st(2));
        s.fp.status &= ~0x200u;
        s.fp.st(0) = mul(s.fp.st(0), s.fp.st(3));
        s.fp.st(1) = add(s.fp.st(1), s.fp.st(0));
        s.fp.pop();
        s.fp.st(0) = physics_solver_detail::root(s.fp.st(0));
        s.fp.st(2) = s.fp.st(0);
        s.fp.status &= ~0x200u;
        s.fp.pop();
        s.fp.status &= ~0x200u;
        s.fp.pop();
        const auto spilled = native_live_support::x87::store_single(s.fp.st(0));
        s.fp.status = std::uint16_t((s.fp.status & ~0x200u) | (spilled.rounded_up ? 0x200u : 0u));
        w(s.memory, s.observe, 0x2b3f6u, s.gp[4], 4, std::uint32_t(spilled.bits));
        s.fp.st(0) = std::fabs(s.fp.st(0));
        s.fp.status &= ~0x200u;
        s.fp.push(ext(f(r(s.memory, 0x46a0ecu, 4))));
        s.fp.status &= ~0x200u;
        s.compare_and_pop(s.fp.st(1));
        s.fp.status &= ~0x200u;
        s.fp.pop();
        if (!s.flags.cf && !s.flags.zf) {
            s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
            s.gp[1] = s.pop();
            s.pop();
            owner_.cursor = 0x2b434u;
        } else {
            s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4], 4)));
            s.xmm[2] = _mm_set_ss(f(r(s.memory, vec, 4)));
            s.xmm[1] = _mm_div_ss(s.xmm[1], s.xmm[0]);
            s.xmm[2] = _mm_mul_ss(s.xmm[2], s.xmm[1]);
            s.xmm[1] = _mm_mul_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, vec + 4u, 4))));
            w(s.memory, s.observe, 0x2b425u, vec, 4, u(_mm_cvtss_f32(s.xmm[2])));
            w(s.memory, s.observe, 0x2b429u, vec + 4u, 4, u(_mm_cvtss_f32(s.xmm[1])));
            s.gp[1] = s.pop();
            s.pop();
            owner_.cursor = 0x2b42fu;
        }
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        return true;
#else
        return false;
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
} // namespace halo2::native_frame_normalize_vector2
