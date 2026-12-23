#pragma once

#include "physics/runtime/native_tu15_frame_body_transform_copy_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_body_transform_copy_fast {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, busy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame body transform copy fast: calls=%llu direct=%llu policy=%llu busy=%llu\n",
            calls, direct, policy, busy);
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
                "HALO2_REFERENCE_FRAME_BODY_TRANSFORM_COPY_FAST",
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
        const Word obj = req.gp[1];
        const Word idx = req.gp[0];
        const Word dst = req.gp[6];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 0x58u || (top & 3u) || top - 0x58u < owner_.low || top > owner_.high ||
            obj > 0xffffffffu - 0x73u || dst > 0xffffffffu - 0x33u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word frame_base = ((top - 8u) & 0xfffffff0u) - 0x40u;
        Word arr{}, entry_ptr{}, body_ptr{}, flags_w{};
        if (!owner_.bank.try_write_extent(frame_base, top - frame_base) ||
            !owner_.unwatched(owner_.receipts, frame_base, top - frame_base) ||
            !owner_.bank.try_write_extent(dst, 0x34u) ||
            !owner_.unwatched(owner_.receipts, dst, 0x34u) ||
            !read_u32(obj + 0x70u, arr) || !read_u32(obj + 4u, flags_w) ||
            !owner_.bank.try_read_view(0x46a0d0u, 4u).has_value()) {
            if (stats) ++stats->policy;
            return false;
        }
        if (((flags_w >> 6u) & 1u) != 0u) {
            if (stats) ++stats->busy;
            return false;
        }
        const Word entry_addr = arr + ((idx * 3u) << 5u) + 0x40u;
        if (!read_u32(entry_addr, entry_ptr) || entry_ptr > 0xffffffffu - 0x3fu ||
            !read_u32(entry_ptr + 0x3cu, body_ptr) || body_ptr > 0xffffffffu - 0xbfu ||
            !owner_.bank.try_read_view(body_ptr + 0x80u, 0x40u).has_value()) {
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
        s.push(0x1d8b90u, s.gp[5]);
        s.gp[5] = s.gp[4];
        s.gp[4] = s.flags.logic(s.gp[4] & 0xfffffff0u, 4);
        s.gp[4] = s.flags.minus(s.gp[4], 0x40u, 4);
        s.gp[2] = arr;
        s.gp[0] = idx + idx * 2u;
        s.gp[0] = s.flags.shift(s.gp[0], 5u, 4);
        s.gp[0] = entry_ptr;
        s.gp[0] = body_ptr;
        s.xmm[0] = v(s.memory, body_ptr + 0x80u);
        s.gp[2] = flags_w;
        s.gp[0] = s.flags.plus(s.gp[0], 0x80u, 4);
        vw(s.memory, s.observe, 0x1d8bb8u, s.gp[4], s.xmm[0]);
        s.xmm[0] = v(s.memory, s.gp[0] + 0x10u);
        vw(s.memory, s.observe, 0x1d8bc0u, s.gp[4] + 0x10u, s.xmm[0]);
        s.xmm[0] = v(s.memory, s.gp[0] + 0x20u);
        s.gp[2] = s.flags.right(s.gp[2], 6u, 4, false);
        s.flags.logic(s.reg(2, 1, 0) & 1u, 1);
        vw(s.memory, s.observe, 0x1d8bcfu, s.gp[4] + 0x20u, s.xmm[0]);
        s.xmm[0] = v(s.memory, s.gp[0] + 0x30u);
        vw(s.memory, s.observe, 0x1d8bd8u, s.gp[4] + 0x30u, s.xmm[0]);
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
        w(s.memory, s.observe, 0x1d8bf4u, dst, 4, u(_mm_cvtss_f32(s.xmm[0])));
        static constexpr Word kSrcOff[12] = {0u, 4u, 8u, 0x10u, 0x14u, 0x18u, 0x20u, 0x24u, 0x28u, 0x30u, 0x34u, 0x38u};
        static constexpr Word kDstOff[12] = {4u, 8u, 0xcu, 0x10u, 0x14u, 0x18u, 0x1cu, 0x20u, 0x24u, 0x28u, 0x2cu, 0x30u};
        for (int i = 0; i < 12; ++i) {
            s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4] + kSrcOff[i], 4)));
            w(s.memory, s.observe, 0x1d8bfdu, dst + kDstOff[i], 4, u(_mm_cvtss_f32(s.xmm[0])));
        }
        s.gp[4] = s.gp[5];
        s.gp[5] = s.pop();
        s.pop();
        owner_.cursor = 0x1d8c7eu;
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
} // namespace halo2::native_frame_body_transform_copy_fast
