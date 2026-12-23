#pragma once

#include "physics/runtime/native_tu15_frame_convex_translate_support.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_convex_translate_support {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, busy{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame convex translate support: calls=%llu direct=%llu busy=%llu policy=%llu\n",
            calls, direct, busy, policy);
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
                "HALO2_REFERENCE_FRAME_CONVEX_TRANSLATE_SUPPORT",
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
    bool try_vec(Word addr) const {
        return (addr & 15u) == 0u && addr <= 0xffffffffu - 15u &&
               owner_.bank.try_read_view(addr, 16u).has_value();
    }
    static float single_spill(long double v) {
#if defined(__x86_64__) && !defined(_MSC_VER)
        float out{};
        asm volatile("fldt %1; fstps %0" : "=m"(out) : "m"(v) : "st");
        return out;
#else
        return static_cast<float>(v);
#endif
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word self = req.gp[1];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 0x40u || (top & 3u) || top - 0x40u < owner_.low || top > owner_.high - 8u ||
            self > 0xffffffffu - 0x33u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word dir_ptr{}, out_ptr{}, inner{}, vtbl{}, method{};
        if (!owner_.bank.try_write_extent(top - 0x40u, 0x40u) ||
            !owner_.unwatched(owner_.receipts, top - 0x40u, 0x40u) ||
            !read_u32(top, dir_ptr) || !read_u32(top + 4u, out_ptr) ||
            !read_u32(self + 0x30u, inner) || !read_u32(inner, vtbl) ||
            vtbl > 0xffffffffu - 0x33u || !read_u32(vtbl + 0x30u, method)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (method != 0x306790u) {
            if (stats) ++stats->busy;
            return false;
        }
        if (!try_vec(self + 0x10u) || !try_vec(inner + 0x10u) || !try_vec(0x461960u) ||
            !try_vec(dir_ptr) || !owner_.bank.try_read_view(0x46a0e8u, 4u).has_value() ||
            (out_ptr & 15u) != 0u || out_ptr > 0xffffffffu - 15u ||
            !owner_.bank.try_write_extent(out_ptr, 16u) ||
            !owner_.unwatched(owner_.receipts, out_ptr, 16u)) {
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
        s.push(0x2e5db0u, s.gp[5]);
        s.gp[5] = s.gp[4];
        s.gp[4] = s.flags.logic(s.gp[4] & 0xfffffff0u, 4);
        s.push(0x2e5db6u, s.gp[1]);
        s.push(0x2e5db7u, s.gp[3]);
        s.gp[3] = dir_ptr;
        s.push(0x2e5dbbu, s.gp[6]);
        s.push(0x2e5dbcu, s.gp[7]);
        s.gp[7] = out_ptr;
        s.gp[6] = self;
        s.gp[1] = inner;
        s.gp[0] = vtbl;
        s.push(0x2e5dc7u, out_ptr);
        s.push(0x2e5dc8u, dir_ptr);
        s.push(0x2e5dc9u, 0x2e5dccu);
        // Inline 0x306790 (hkBoxShape::getSupportingVertex)
        {
            s.push(0x306790u, s.gp[5]);
            const Word saved_ebp = s.gp[4];
            s.xmm[0] = v(s.memory, inner + 0x10u);
            s.gp[0] = out_ptr;
            s.gp[1] = dir_ptr;
            vw(s.memory, s.observe, 0x30679du, out_ptr, s.xmm[0]);
            s.xmm[1] = v(s.memory, 0x461960u);
            s.xmm[2] = v(s.memory, dir_ptr);
            s.xmm[2] = _mm_and_ps(s.xmm[2], s.xmm[1]);
            s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[2]);
            Word edx = static_cast<Word>(_mm_movemask_ps(s.xmm[0]));
            edx = s.flags.logic(edx & 7u, 4);
            s.gp[4] = s.flags.logic(saved_ebp & 0xfffffff0u, 4);
            edx = s.flags.logic(edx | 0x3f000000u, 4);
            s.gp[2] = edx;
            vw(s.memory, s.observe, 0x3067bfu, out_ptr, s.xmm[0]);
            w(s.memory, s.observe, 0x3067c2u, out_ptr + 0xcu, 4, edx);
            s.gp[4] = saved_ebp;
            s.gp[5] = s.pop();
            s.pop();
            s.gp[4] += 8u;
        }
        s.xmm[1] = v(s.memory, s.gp[6] + 0x10u);
        s.xmm[2] = v(s.memory, s.gp[3]);
        s.xmm[0] = _mm_mul_ps(s.xmm[1], s.xmm[2]);
        s.xmm[2] = _mm_shuffle_ps(s.xmm[0], s.xmm[0], 85);
        s.xmm[3] = s.xmm[0];
        s.xmm[2] = _mm_add_ss(s.xmm[2], s.xmm[0]);
        s.xmm[3] = _mm_shuffle_ps(s.xmm[3], s.xmm[0], 170);
        s.gp[1] = s.gp[4] + 0xcu;
        s.xmm[3] = _mm_add_ss(s.xmm[3], s.xmm[2]);
        w(s.memory, s.observe, 0x2e5df3u, s.gp[1], 4, u(_mm_cvtss_f32(s.xmm[3])));
        s.fp.push(ext(f(r(s.memory, s.gp[4] + 0xcu, 4))));
        s.fp.comparison(ext(f(r(s.memory, 0x46a0e8u, 4))), 1);
        s.set(0, s.fp.word(), 2, 0);
        s.flags.logic(s.reg(0, 1, 8) & 0x41u, 1);
        if (s.flags.zf) {
            s.xmm[0] = v(s.memory, s.gp[7]);
            s.fp.push(ext(f(r(s.memory, s.gp[7] + 0xcu, 4))));
            s.xmm[0] = _mm_add_ps(s.xmm[0], s.xmm[1]);
            vw(s.memory, s.observe, 0x2e5e11u, s.gp[7], s.xmm[0]);
            w(s.memory, s.observe, 0x2e5e14u, s.gp[7] + 0xcu, 4, u(single_spill(s.fp.st(0))));
            s.fp.pop();
        }
        s.gp[7] = s.pop();
        s.gp[6] = s.pop();
        s.gp[3] = s.pop();
        s.gp[4] = s.gp[5];
        s.gp[5] = s.pop();
        s.pop();
        s.gp[4] += 8u;
        owner_.cursor = 0x2e5e1du;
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
} // namespace halo2::native_frame_convex_translate_support
