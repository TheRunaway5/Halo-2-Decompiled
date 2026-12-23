#pragma once

#include "physics/runtime/native_tu15_frame_quaternion_transform.hpp"
#include "rendering/renderer/native_tu15_quaternion_matrix.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_quaternion_transform {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame quaternion transform: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_QUATERNION_TRANSFORM",
                "HALO2_REFERENCE_QUATERNION_MATRIX", "HALO2_VERIFY_QUATERNION_MATRIX",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_WRITE_DISPATCH",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SCALAR_STACK_POPS",
                "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SCOPED_ACCESS",
                "HALO2_REFERENCE_EMPTY_FP_TRANSFER", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                "HALO2_REFERENCE_DIRECT_WRITE_FUSION", "HALO2_REFERENCE_WARM_SCALAR_STORE",
                "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference() ||
               native_quaternion_matrix_detail::reference_mode() ||
               native_quaternion_matrix_detail::verify_mode();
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
        const Word quat = req.gp[1];
        const Word dst = req.gp[2];
        const Word pos = req.gp[6];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 24u || (top & 3u) || top - 24u < owner_.low || top > owner_.high ||
            quat > 0xffffffffu - 0xfu || dst > 0xffffffffu - 0x33u || pos > 0xffffffffu - 0xbu ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if constexpr (requires { s.active_mmx; }) {
            if (s.active_mmx) {
                if (stats) ++stats->policy;
                return false;
            }
        }
        if (!owner_.bank.try_write_extent(top - 24u, 24u) ||
            !owner_.unwatched(owner_.receipts, top - 24u, 24u) ||
            !owner_.bank.try_read_view(quat, 0x10u).has_value() ||
            !owner_.bank.try_read_view(pos, 0xcu).has_value() ||
            !owner_.bank.try_read_view(0x46a0d0u, 4u).has_value() ||
            !owner_.bank.try_read_view(0x46a0d4u, 4u).has_value() ||
            !owner_.bank.try_write_extent(dst, 0x34u) ||
            !owner_.unwatched(owner_.receipts, dst, 0x34u)) {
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
        s.gp[0] = dst + 4u;
        s.push(0x144cb3u, 0x144cb8u);
        auto unreachable = [](State &) { std::terminate(); };
        if (!native_quaternion_matrix_detail::bridge(s, unreachable)) std::terminate();
        s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
        s.gp[0] = s.gp[2] + 0x28u;
        w(s.memory, s.observe, 0x144cbeu, s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[0])));
        w(s.memory, s.observe, 0x144cc2u, s.gp[2] + 0x2cu, 4, u(_mm_cvtss_f32(s.xmm[0])));
        w(s.memory, s.observe, 0x144cc7u, s.gp[2] + 0x30u, 4, u(_mm_cvtss_f32(s.xmm[0])));
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
        w(s.memory, s.observe, 0x144cd4u, s.gp[2], 4, u(_mm_cvtss_f32(s.xmm[0])));
        s.gp[1] = r(s.memory, s.gp[6], 4);
        w(s.memory, s.observe, 0x144cdau, s.gp[0], 4, s.gp[1]);
        s.gp[2] = r(s.memory, s.gp[6] + 4u, 4);
        w(s.memory, s.observe, 0x144cdfu, s.gp[0] + 4u, 4, s.gp[2]);
        s.gp[1] = r(s.memory, s.gp[6] + 8u, 4);
        w(s.memory, s.observe, 0x144ce5u, s.gp[0] + 8u, 4, s.gp[1]);
        s.pop();
        owner_.cursor = 0x144ce8u;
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
} // namespace halo2::native_frame_quaternion_transform
