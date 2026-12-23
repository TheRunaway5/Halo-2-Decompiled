#pragma once

#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_frame_matrix3x3_to_quaternion.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_matrix3x3_to_quaternion {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame matrix3x3 to quaternion: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_MATRIX3X3_TO_QUATERNION",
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
        const Word mat = req.gp[1];
        const Word out = req.gp[3];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 20u || (top & 3u) || top - 20u < owner_.low || top > owner_.high ||
            mat > 0xffffffffu - 0x23u || out > 0xffffffffu - 0xfu ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 20u, 20u) ||
            !owner_.unwatched(owner_.receipts, top - 20u, 20u) ||
            !owner_.bank.try_read_view(mat, 0x24u).has_value() ||
            !owner_.bank.try_write_extent(out, 0x10u) ||
            !owner_.unwatched(owner_.receipts, out, 0x10u) ||
            !owner_.bank.try_read_view(0x46a0ccu, 8u).has_value() ||
            !owner_.bank.try_read_view(0x46a130u, 4u).has_value()) {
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
        s.push(0x144a60u, s.gp[1]);
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x10u + mat, 4)));
        s.xmm[0] = _mm_add_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, mat, 4))));
        s.xmm[0] = _mm_add_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x20u + mat, 4))));
        s.xmm[1] = _mm_xor_ps(s.xmm[1], s.xmm[1]);
        s.flags.scalar_compare(s.xmm[0], s.xmm[1], false);
        w(s.memory, s.observe, 0x144a75u, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
        if (!(s.flags.cf || s.flags.zf)) {
            s.fp.push(ext(f(r(s.memory, s.gp[4], 4)))); s.fp.status &= ~0x200u;
            s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a130u, 4)));
            s.fp.st(0) = add(s.fp.st(0), ext(f(r(s.memory, 0x46a0d0u, 4))));
            s.fp.st(0) = physics_solver_detail::root(s.fp.st(0));
            s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a0ccu, 4))));
            w(s.memory, s.observe, 0x144a95u, s.gp[4], 4, native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
            s.xmm[0] = _mm_div_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, s.gp[4], 4))));
            w(s.memory, s.observe, 0x144a9du, 0xcu + out, 4, native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
            s.fp.pop();
            s.xmm[2] = _mm_set_ss(f(r(s.memory, 0x14u + mat, 4)));
            s.xmm[2] = _mm_sub_ss(s.xmm[2], _mm_set_ss(f(r(s.memory, 0x1cu + mat, 4))));
            s.xmm[2] = _mm_mul_ss(s.xmm[2], s.xmm[0]);
            w(s.memory, s.observe, 0x144aaeu, out, 4, u(_mm_cvtss_f32(s.xmm[2])));
            s.xmm[2] = _mm_set_ss(f(r(s.memory, 0x18u + mat, 4)));
            s.xmm[2] = _mm_sub_ss(s.xmm[2], _mm_set_ss(f(r(s.memory, 8u + mat, 4))));
            s.xmm[2] = _mm_mul_ss(s.xmm[2], s.xmm[0]);
            w(s.memory, s.observe, 0x144ac0u, 4u + out, 4, u(_mm_cvtss_f32(s.xmm[2])));
            s.xmm[2] = _mm_set_ss(f(r(s.memory, 4u + mat, 4)));
            s.xmm[2] = _mm_sub_ss(s.xmm[2], _mm_set_ss(f(r(s.memory, 0xcu + mat, 4))));
            s.xmm[2] = _mm_mul_ss(s.xmm[2], s.xmm[0]);
            w(s.memory, s.observe, 0x144ad3u, 8u + out, 4, u(_mm_cvtss_f32(s.xmm[2])));
        } else {
            s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x10u + mat, 4)));
            s.push(0x144ae2u, s.gp[5]);
            s.push(0x144ae3u, s.gp[6]);
            s.gp[6] = s.flags.logic(0u, 4);
            s.flags.scalar_compare(s.xmm[0], _mm_set_ss(f(r(s.memory, mat, 4))), false);
            s.push(0x144ae9u, s.gp[7]);
            if (!(s.flags.cf || s.flags.zf)) s.gp[6] = 1u;
            s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x20u + mat, 4)));
            s.gp[0] = s.flags.shift(s.gp[6], 4u, 4);
            s.flags.scalar_compare(s.xmm[0], _mm_set_ss(f(r(s.memory, s.gp[0] + mat, 4))), false);
            if (!(s.flags.cf || s.flags.zf)) s.gp[6] = 2u;
            s.gp[0] = 1u + s.gp[6];
            s.gp[2] = si(s.gp[0]) < 0 ? 0xffffffffu : 0u;
            s.gp[7] = 3u;
            s.quotient(s.gp[7], true);
            s.gp[0] = 2u + s.gp[6];
            s.gp[5] = 3u;
            s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a130u, 4)));
            s.gp[7] = s.gp[2];
            s.gp[2] = si(s.gp[0]) < 0 ? 0xffffffffu : 0u;
            s.quotient(s.gp[5], true);
            s.gp[0] = s.flags.shift(s.gp[6], 4u, 4);
            s.gp[5] = s.flags.shift(s.gp[7], 4u, 4);
            s.fp.push(ext(f(r(s.memory, s.gp[0] + mat, 4)))); s.fp.status &= ~0x200u;
            s.fp.st(0) = sub(s.fp.st(0), ext(f(r(s.memory, mat + s.gp[5], 4))));
            s.gp[0] = s.flags.shift(s.gp[2], 4u, 4);
            s.fp.st(0) = sub(s.fp.st(0), ext(f(r(s.memory, s.gp[0] + mat, 4))));
            s.gp[0] = s.gp[7] + s.gp[7] * 2u;
            s.gp[0] = s.flags.plus(s.gp[0], s.gp[2], 4);
            s.gp[5] = s.gp[2] + s.gp[2] * 2u;
            s.fp.st(0) = add(s.fp.st(0), ext(f(r(s.memory, 0x46a0d0u, 4))));
            s.gp[5] = s.flags.plus(s.gp[5], s.gp[7], 4);
            s.fp.st(0) = physics_solver_detail::root(s.fp.st(0));
            s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a0ccu, 4))));
            w(s.memory, s.observe, 0x144b56u, 0xcu + s.gp[4], 4, native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
            s.xmm[0] = _mm_div_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0xcu + s.gp[4], 4))));
            w(s.memory, s.observe, 0x144b60u, out + s.gp[6] * 4u, 4, native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
            s.fp.pop();
            s.xmm[2] = _mm_set_ss(f(r(s.memory, mat + s.gp[0] * 4u, 4)));
            s.xmm[2] = _mm_sub_ss(s.xmm[2], _mm_set_ss(f(r(s.memory, mat + s.gp[5] * 4u, 4))));
            s.xmm[2] = _mm_mul_ss(s.xmm[2], s.xmm[0]);
            w(s.memory, s.observe, 0x144b71u, 0xcu + out, 4, u(_mm_cvtss_f32(s.xmm[2])));
            s.gp[0] = s.gp[6] + s.gp[6] * 2u;
            s.gp[5] = s.gp[0] + s.gp[7];
            s.xmm[2] = _mm_set_ss(f(r(s.memory, mat + s.gp[5] * 4u, 4)));
            s.gp[0] = s.gp[7] + s.gp[7] * 2u;
            s.gp[0] = s.flags.plus(s.gp[0], s.gp[6], 4);
            s.xmm[2] = _mm_add_ss(s.xmm[2], _mm_set_ss(f(r(s.memory, mat + s.gp[0] * 4u, 4))));
            s.xmm[2] = _mm_mul_ss(s.xmm[2], s.xmm[0]);
            w(s.memory, s.observe, 0x144b8fu, out + s.gp[7] * 4u, 4, u(_mm_cvtss_f32(s.xmm[2])));
            s.gp[0] = s.gp[6] + s.gp[6] * 2u;
            s.gp[7] = s.gp[0] + s.gp[2];
            s.xmm[2] = _mm_set_ss(f(r(s.memory, mat + s.gp[7] * 4u, 4)));
            s.gp[0] = s.gp[2] + s.gp[2] * 2u;
            s.gp[0] = s.flags.plus(s.gp[0], s.gp[6], 4);
            s.xmm[2] = _mm_add_ss(s.xmm[2], _mm_set_ss(f(r(s.memory, mat + s.gp[0] * 4u, 4))));
            s.gp[7] = s.pop();
            s.gp[6] = s.pop();
            s.xmm[2] = _mm_mul_ss(s.xmm[2], s.xmm[0]);
            w(s.memory, s.observe, 0x144bafu, out + s.gp[2] * 4u, 4, u(_mm_cvtss_f32(s.xmm[2])));
            s.gp[5] = s.pop();
        }
        s.flags.scalar_compare(s.xmm[1], _mm_set_ss(f(r(s.memory, 0xcu + out, 4))), false);
        s.gp[0] = out;
        if (!(s.flags.cf || s.flags.zf)) {
            s.xmm[0] = _mm_sub_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, 0xcu + out, 4))));
            w(s.memory, s.observe, 0x144bc5u, 0xcu + out, 4, u(_mm_cvtss_f32(s.xmm[0])));
            s.xmm[0] = _mm_sub_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, out, 4))));
            w(s.memory, s.observe, 0x144bd1u, out, 4, u(_mm_cvtss_f32(s.xmm[0])));
            s.xmm[0] = _mm_sub_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, 4u + out, 4))));
            s.xmm[1] = _mm_sub_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, 8u + out, 4))));
            w(s.memory, s.observe, 0x144be2u, 4u + out, 4, u(_mm_cvtss_f32(s.xmm[0])));
            w(s.memory, s.observe, 0x144be7u, 8u + out, 4, u(_mm_cvtss_f32(s.xmm[1])));
        }
        s.gp[1] = s.pop();
        s.pop();
        owner_.cursor = 0x144bedu;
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
} // namespace halo2::native_frame_matrix3x3_to_quaternion
