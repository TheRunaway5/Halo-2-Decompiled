#pragma once

#include "physics/runtime/native_tu15_frame_havok_inv_transform_vec.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_havok_inv_transform_vec {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame havok inv transform vec: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_HAVOK_INV_TRANSFORM_VEC",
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
    bool read_u32(Word addr, Word &out) const {
        if (addr > 0xffffffffu - 3u) return false;
        const auto v = owner_.bank.try_read_view(addr, 4u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 4u);
        return true;
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word dst = req.gp[1];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high - 8u ||
            dst > 0xffffffffu - 0xfu ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word xform{}, vec{};
        if (!owner_.bank.try_write_extent(top - 8u, 8u) ||
            !owner_.unwatched(owner_.receipts, top - 8u, 8u) ||
            !read_u32(top, xform) || !read_u32(top + 4u, vec) ||
            xform > 0xffffffffu - 0x3fu || vec > 0xffffffffu - 0xfu ||
            !owner_.bank.try_read_view(xform, 0x40u).has_value() ||
            !owner_.bank.try_read_view(vec, 0x10u).has_value() ||
            !owner_.bank.try_write_extent(dst, 0x10u) ||
            !owner_.unwatched(owner_.receipts, dst, 0x10u)) {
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
        s.push(0x2e46e0u, s.gp[5]);
        s.gp[5] = s.gp[4];
        s.gp[4] = s.flags.logic(s.gp[4] & 0xfffffff0u, 4);
        s.gp[0] = xform;
        s.xmm[3] = v(s.memory, 0x20u + xform);
        s.xmm[1] = v(s.memory, 0x30u + xform);
        s.gp[2] = vec;
        s.xmm[0] = v(s.memory, vec);
        s.xmm[2] = v(s.memory, xform);
        s.xmm[5] = v(s.memory, 0x10u + xform);
        s.xmm[0] = _mm_sub_ps(s.xmm[0], s.xmm[1]);
        s.xmm[4] = _mm_shuffle_ps(s.xmm[3], s.xmm[3], 68);
        s.xmm[7] = _mm_shuffle_ps(s.xmm[3], s.xmm[3], 238);
        s.xmm[1] = _mm_shuffle_ps(s.xmm[2], s.xmm[5], 68);
        s.xmm[2] = _mm_shuffle_ps(s.xmm[2], s.xmm[5], 238);
        s.xmm[3] = _mm_shuffle_ps(s.xmm[0], s.xmm[0], 85);
        s.xmm[5] = _mm_mul_ps(_mm_shuffle_ps(s.xmm[1], s.xmm[4], 221), s.xmm[3]);
        s.xmm[1] = _mm_shuffle_ps(s.xmm[1], s.xmm[4], 136);
        s.xmm[3] = _mm_shuffle_ps(s.xmm[0], s.xmm[0], 0);
        s.xmm[6] = _mm_shuffle_ps(s.xmm[0], s.xmm[0], 170);
        s.xmm[1] = _mm_mul_ps(s.xmm[1], s.xmm[3]);
        s.xmm[2] = _mm_mul_ps(_mm_shuffle_ps(s.xmm[2], s.xmm[7], 136), s.xmm[6]);
        s.xmm[1] = _mm_add_ps(_mm_add_ps(s.xmm[1], s.xmm[5]), s.xmm[2]);
        vw(s.memory, s.observe, 0x2e474du, dst, s.xmm[1]);
        s.gp[4] = s.gp[5];
        s.gp[5] = s.pop();
        s.pop();
        s.gp[4] += 8u;
        owner_.cursor = 0x2e4753u;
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
} // namespace halo2::native_frame_havok_inv_transform_vec
