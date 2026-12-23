#pragma once

#include "physics/runtime/native_tu15_frame_inverse_transform_point.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_inverse_transform_point {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame inverse transform point: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_INVERSE_TRANSFORM_POINT",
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
        const Word xform = req.gp[1];
        const Word dst = req.gp[2];
        const Word src = req.gp[6];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 4u || (top & 3u) || top - 4u < owner_.low || top > owner_.high ||
            xform > 0xffffffffu - 0x33u || src > 0xffffffffu - 0xbu || dst > 0xffffffffu - 0xbu ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 4u, 4u) ||
            !owner_.unwatched(owner_.receipts, top - 4u, 4u) ||
            !owner_.bank.try_read_view(xform, 0x34u).has_value() ||
            !owner_.bank.try_read_view(src, 0xcu).has_value() ||
            !owner_.bank.try_read_view(0x46a0d0u, 4u).has_value() ||
            !owner_.bank.try_write_extent(dst, 0xcu) ||
            !owner_.unwatched(owner_.receipts, dst, 0xcu)) {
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
        s.xmm[1] = _mm_set_ss(f(r(s.memory, xform, 4)));
        s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
        s.flags.scalar_compare(s.xmm[1], s.xmm[0], true);
        s.set(0, s.flags.bits() | 2u, 1, 8);
        s.flags.logic(s.reg(0, 1, 8) & 0x44u, 1);
        Word exit_pc{};
        if (!s.flags.pf) {
            w(s.memory, s.observe, 0x1452dfu, dst + 0u, 4, u(_mm_cvtss_f32(s.xmm[0])));
            w(s.memory, s.observe, 0x1452e3u, dst + 4u, 4, u(_mm_cvtss_f32(s.xmm[0])));
            w(s.memory, s.observe, 0x1452e8u, dst + 8u, 4, u(_mm_cvtss_f32(s.xmm[0])));
            s.gp[0] = dst;
            exit_pc = 0x1452efu;
        } else {
            s.xmm[4] = _mm_set_ss(f(r(s.memory, xform, 4)));
            s.xmm[3] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
            s.xmm[0] = _mm_sub_ss(_mm_set_ss(f(r(s.memory, src + 0u, 4))), _mm_set_ss(f(r(s.memory, xform + 0x28u, 4))));
            s.xmm[1] = _mm_sub_ss(_mm_set_ss(f(r(s.memory, src + 4u, 4))), _mm_set_ss(f(r(s.memory, xform + 0x2cu, 4))));
            s.xmm[2] = _mm_sub_ss(_mm_set_ss(f(r(s.memory, src + 8u, 4))), _mm_set_ss(f(r(s.memory, xform + 0x30u, 4))));
            s.flags.scalar_compare(s.xmm[4], s.xmm[3], true);
            s.set(0, s.flags.bits() | 2u, 1, 8);
            s.flags.logic(s.reg(0, 1, 8) & 0x44u, 1);
            if (s.flags.pf) {
                s.xmm[3] = _mm_div_ss(s.xmm[3], s.xmm[4]);
                s.xmm[4] = _mm_mul_ss(s.xmm[3], s.xmm[0]);
                s.xmm[0] = s.xmm[4];
                s.xmm[4] = _mm_mul_ss(s.xmm[3], s.xmm[1]);
                s.xmm[3] = _mm_mul_ss(s.xmm[3], s.xmm[2]);
                s.xmm[1] = s.xmm[4];
                s.xmm[2] = s.xmm[3];
            }
            s.xmm[3] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, xform + 0xcu, 4))), s.xmm[2]);
            s.xmm[4] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, xform + 8u, 4))), s.xmm[1]);
            s.xmm[3] = _mm_add_ss(s.xmm[3], s.xmm[4]);
            s.xmm[4] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, xform + 4u, 4))), s.xmm[0]);
            s.xmm[3] = _mm_add_ss(s.xmm[3], s.xmm[4]);
            w(s.memory, s.observe, 0x145288u, dst + 0u, 4, u(_mm_cvtss_f32(s.xmm[3])));

            s.xmm[3] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, xform + 0x18u, 4))), s.xmm[2]);
            s.xmm[4] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, xform + 0x14u, 4))), s.xmm[1]);
            s.xmm[3] = _mm_add_ss(s.xmm[3], s.xmm[4]);
            s.xmm[4] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, xform + 0x10u, 4))), s.xmm[0]);
            s.xmm[3] = _mm_add_ss(s.xmm[3], s.xmm[4]);
            w(s.memory, s.observe, 0x1452afu, dst + 4u, 4, u(_mm_cvtss_f32(s.xmm[3])));

            s.xmm[3] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, xform + 0x24u, 4))), s.xmm[2]);
            s.xmm[2] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, xform + 0x20u, 4))), s.xmm[1]);
            s.xmm[1] = _mm_set_ss(f(r(s.memory, xform + 0x1cu, 4)));
            s.xmm[3] = _mm_add_ss(s.xmm[3], s.xmm[2]);
            s.xmm[1] = _mm_mul_ss(s.xmm[1], s.xmm[0]);
            s.xmm[3] = _mm_add_ss(s.xmm[3], s.xmm[1]);
            w(s.memory, s.observe, 0x1452d7u, dst + 8u, 4, u(_mm_cvtss_f32(s.xmm[3])));
            s.gp[0] = dst;
            exit_pc = 0x1452deu;
        }
        s.pop();
        owner_.cursor = exit_pc;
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
} // namespace halo2::native_frame_inverse_transform_point
