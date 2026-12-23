#pragma once

#include "physics/runtime/native_tu15_frame_box_aabb.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_box_aabb {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame box aabb: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_BOX_AABB",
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
    bool try_u32(Word addr, Word &out) const {
        if (addr > 0xffffffffu - 3u) return false;
        const auto v = owner_.bank.try_read_view(addr, 4u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 4u);
        return true;
    }
    bool try_vec(Word addr) const {
        return (addr & 15u) == 0u && addr <= 0xffffffffu - 15u &&
               owner_.bank.try_read_view(addr, 16u).has_value();
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word self = req.gp[1];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 0x50u || (top & 3u) || top - 0x50u < owner_.low || top > owner_.high - 12u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word xform{}, tol_bits{}, out_ptr{}, radius_bits{};
        if (!owner_.bank.try_write_extent(top - 0x50u, 0x50u) ||
            !owner_.unwatched(owner_.receipts, top - 0x50u, 0x50u) ||
            !try_u32(top, xform) || !try_u32(top + 4u, tol_bits) || !try_u32(top + 8u, out_ptr) ||
            !try_u32(self + 0xcu, radius_bits) ||
            !try_vec(self + 0x10u) || !try_vec(0x461950u) || !try_vec(0x461960u) ||
            (xform & 15u) != 0u || xform > 0xffffffffu - 0x3fu ||
            !owner_.bank.try_read_view(xform, 0x40u).has_value() ||
            (out_ptr & 15u) != 0u || out_ptr > 0xffffffffu - 0x1fu ||
            !owner_.bank.try_write_extent(out_ptr, 0x20u) ||
            !owner_.unwatched(owner_.receipts, out_ptr, 0x20u)) {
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
        // 0x306760 body
        s.gp[0] = out_ptr;
        s.fp.push(ext(f(tol_bits)));
        s.fp.st(0) = add(s.fp.st(0), ext(f(radius_bits)));
        s.push(0x30676bu, out_ptr);
        s.push(0x30676cu, self);
        const Word half_ext_ptr = s.flags.plus(self, 0x10u, 4);
        const Word tol_sum = u(spill(s.fp.st(0)));
        w(s.memory, s.observe, 0x306770u, s.gp[4], 4, tol_sum);
        s.fp.pop();
        s.push(0x306773u, half_ext_ptr);
        s.push(0x306778u, xform);
        s.push(0x306779u, 0x30677eu);
        // Inlined 0x306690 body
        s.push(0x306690u, s.gp[5]);
        const Word inner_ebp = s.gp[4];
        s.gp[4] = s.flags.logic(inner_ebp & 0xfffffff0u, 4);
        s.gp[4] = s.flags.minus(s.gp[4], 0x10u, 4);
        s.gp[1] = half_ext_ptr;
        s.xmm[0] = v(s.memory, half_ext_ptr);
        s.gp[1] = xform;
        s.xmm[2] = v(s.memory, xform + 0x20u);
        s.xmm[3] = v(s.memory, 0x461950u);
        s.gp[2] = tol_sum;
        s.gp[0] = out_ptr;
        s.xmm[4] = _mm_shuffle_ps(s.xmm[0], s.xmm[0], 170);
        s.xmm[4] = _mm_mul_ps(s.xmm[4], s.xmm[2]);
        s.xmm[2] = s.xmm[4];
        s.xmm[4] = _mm_shuffle_ps(s.xmm[0], s.xmm[0], 85);
        w(s.memory, s.observe, 0x3066c7u, s.gp[4] + 0xcu, 4, tol_sum);
        s.xmm[1] = _mm_set_ss(f(tol_sum));
        s.xmm[1] = _mm_shuffle_ps(s.xmm[1], s.xmm[1], 0);
        s.xmm[5] = _mm_shuffle_ps(s.xmm[0], s.xmm[0], 0);
        s.xmm[2] = _mm_and_ps(s.xmm[2], s.xmm[3]);
        s.xmm[2] = _mm_add_ps(s.xmm[2], s.xmm[1]);
        s.xmm[1] = v(s.memory, xform + 0x10u);
        s.xmm[4] = _mm_mul_ps(s.xmm[4], s.xmm[1]);
        s.xmm[1] = v(s.memory, xform);
        s.xmm[5] = _mm_mul_ps(s.xmm[5], s.xmm[1]);
        s.xmm[5] = _mm_and_ps(s.xmm[5], s.xmm[3]);
        s.xmm[4] = _mm_and_ps(s.xmm[4], s.xmm[3]);
        s.xmm[0] = _mm_add_ps(_mm_add_ps(s.xmm[5], s.xmm[4]), s.xmm[2]);
        vw(s.memory, s.observe, 0x3066feu, out_ptr + 0x10u, s.xmm[0]);
        s.xmm[1] = v(s.memory, 0x461960u);
        s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[1]);
        vw(s.memory, s.observe, 0x30670cu, out_ptr, s.xmm[0]);
        s.xmm[0] = v(s.memory, xform + 0x30u);
        s.xmm[1] = v(s.memory, out_ptr + 0x10u);
        s.xmm[1] = _mm_add_ps(s.xmm[1], s.xmm[0]);
        vw(s.memory, s.observe, 0x30671au, out_ptr + 0x10u, s.xmm[1]);
        s.xmm[0] = v(s.memory, xform + 0x30u);
        s.xmm[1] = v(s.memory, out_ptr);
        s.xmm[1] = _mm_add_ps(s.xmm[1], s.xmm[0]);
        vw(s.memory, s.observe, 0x306728u, out_ptr, s.xmm[1]);
        s.gp[4] = inner_ebp;
        s.gp[5] = s.pop();
        s.pop(); // return from 0x306690
        // Epilogue of 0x306760
        s.gp[4] = s.flags.plus(s.gp[4], 0x10u, 4);
        s.pop();
        s.gp[4] += 12u;
        owner_.cursor = 0x306781u;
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
} // namespace halo2::native_frame_box_aabb
