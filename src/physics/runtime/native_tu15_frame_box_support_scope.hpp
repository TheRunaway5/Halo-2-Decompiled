#pragma once

#include "physics/runtime/native_tu15_frame_box_support.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_box_support {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame box support: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_BOX_SUPPORT",
                "HALO2_REFERENCE_BOX_SHAPE_SUPPORT",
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
            top < 0x10u || (top & 3u) || top - 0x10u < owner_.low || top > owner_.high - 8u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word dir_ptr{}, out_ptr{};
        if (!owner_.bank.try_write_extent(top - 8u, 8u) ||
            !owner_.unwatched(owner_.receipts, top - 8u, 8u) ||
            !try_u32(top, dir_ptr) || !try_u32(top + 4u, out_ptr) ||
            !try_vec(self + 0x10u) || !try_vec(0x461960u) || !try_vec(dir_ptr) ||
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
        s.push(0x306790u, s.gp[5]);
        const Word saved_ebp = s.gp[4];
        s.xmm[0] = v(s.memory, self + 0x10u);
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
        owner_.cursor = 0x3067c8u;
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
} // namespace halo2::native_frame_box_support
