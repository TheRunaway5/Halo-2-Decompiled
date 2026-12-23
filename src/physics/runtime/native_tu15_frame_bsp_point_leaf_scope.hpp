#pragma once

#include "physics/runtime/native_tu15_frame_bsp_point_leaf.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_bsp_point_leaf {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame bsp point leaf: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_BSP_POINT_LEAF", "HALO2_REFERENCE_BSP_POINT_LEAF",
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

// Dry-run validation for TU1.5 0x14cdb0 (BSP point-in-leaf walk).
// Verifies every read address is backed before mutating guest state and returns
// the resulting leaf index in out_leaf (0xffffffffu on miss).
inline bool preflight(const SourceRuntimeMemory &bank, Word root_node, Word bsp, Word pt, Word &out_leaf) {
    auto try_u32 = [&](Word addr, Word &out) -> bool {
        if (addr > 0xffffffffu - 3u) return false;
        const auto v = bank.try_read_view(addr, 4u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 4u);
        return true;
    };
    auto try_u16 = [&](Word addr, std::uint16_t &out) -> bool {
        if (addr > 0xffffffffu - 1u) return false;
        const auto v = bank.try_read_view(addr, 2u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 2u);
        return true;
    };
    Word nodes{}, planes{}, px{}, py{}, pz{};
    if (!try_u32(bsp + 4u, nodes) || !try_u32(bsp + 0xcu, planes) ||
        !try_u32(pt, px) || !try_u32(pt + 4u, py) || !try_u32(pt + 8u, pz))
        return false;
    const __m128 zero = _mm_setzero_ps();
    const __m128 vx = _mm_set_ss(physics_step_detail::f(px));
    const __m128 vy = _mm_set_ss(physics_step_detail::f(py));
    const __m128 vz = _mm_set_ss(physics_step_detail::f(pz));
    Word cur = root_node;
    for (unsigned iter = 0; iter < 1024u; ++iter) {
        const Word node_addr = nodes + (cur & 0x7fffffu) * 8u;
        std::uint16_t plane_i16{};
        if (!try_u16(node_addr, plane_i16)) return false;
        const Word plane_addr = planes + (static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(plane_i16))) << 4u);
        Word p0{}, p1{}, p2{}, p3{};
        if (!try_u32(plane_addr + 8u, p2) || !try_u32(plane_addr + 4u, p1) ||
            !try_u32(plane_addr, p0) || !try_u32(plane_addr + 0xcu, p3))
            return false;
        __m128 acc = _mm_mul_ss(_mm_set_ss(physics_step_detail::f(p2)), vz);
        acc = _mm_add_ss(acc, _mm_mul_ss(_mm_set_ss(physics_step_detail::f(p1)), vy));
        acc = _mm_add_ss(acc, _mm_mul_ss(_mm_set_ss(physics_step_detail::f(p0)), vx));
        acc = _mm_sub_ss(acc, _mm_set_ss(physics_step_detail::f(p3)));
        physics_world_runtime_detail::Flags fl{};
        fl.scalar_compare(acc, zero, false);
        const Word side = fl.cf ? 0u : 1u;
        Word child_raw{};
        if (!try_u32(node_addr + side * 3u + 1u, child_raw)) return false;
        const Word child = static_cast<Word>(static_cast<std::int32_t>(child_raw) >> 8);
        cur = child;
        if (cur & 0x800000u) {
            out_leaf = (cur == 0xffffffffu) ? 0xffffffffu : (cur & 0x7fffffu);
            return true;
        }
    }
    return false;
}

// Executes TU1.5 0x14cdb0 with bit-exact register/flag/XMM/stack behavior.
// Caller must have already pushed the return address onto s's stack.
inline Word execute(State &s) {
    using physics_step_detail::f;
    using physics_step_detail::r;
    s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
    s.push(0x14cdb3u, s.gp[6]);
    s.gp[6] = r(s.memory, s.gp[1] + 4u, 4);
    s.push(0x14cdb7u, s.gp[7]);
    s.gp[7] = r(s.memory, s.gp[1] + 0xcu, 4);
    for (;;) {
        s.gp[0] = s.flags.logic(s.gp[0] & 0x7fffffu, 4);
        s.gp[1] = s.gp[6] + s.gp[0] * 8u;
        const auto plane_u16 = static_cast<std::uint16_t>(r(s.memory, s.gp[1], 2));
        s.gp[0] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(plane_u16)));
        s.gp[0] = s.flags.shift(s.gp[0], 4u, 4);
        s.xmm[1] = _mm_set_ss(f(r(s.memory, s.gp[0] + s.gp[7] + 8u, 4)));
        s.xmm[1] = _mm_mul_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, s.gp[2] + 8u, 4))));
        s.xmm[2] = _mm_set_ss(f(r(s.memory, s.gp[0] + s.gp[7] + 4u, 4)));
        s.xmm[2] = _mm_mul_ss(s.xmm[2], _mm_set_ss(f(r(s.memory, s.gp[2] + 4u, 4))));
        s.gp[0] = s.flags.plus(s.gp[0], s.gp[7], 4);
        s.xmm[1] = _mm_add_ss(s.xmm[1], s.xmm[2]);
        s.xmm[2] = _mm_set_ss(f(r(s.memory, s.gp[0], 4)));
        s.xmm[2] = _mm_mul_ss(s.xmm[2], _mm_set_ss(f(r(s.memory, s.gp[2], 4))));
        s.xmm[1] = _mm_add_ss(s.xmm[1], s.xmm[2]);
        s.xmm[1] = _mm_sub_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, s.gp[0] + 0xcu, 4))));
        s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
        if (!s.flags.cf) {
            s.set(0, 1u, 1, 0);
        } else {
            s.set(0, s.flags.logic(0u, 1), 1, 0);
        }
        s.gp[0] = s.reg(0, 1, 0);
        s.gp[1] = s.gp[1] + s.gp[0] * 2u;
        s.gp[0] = r(s.memory, s.gp[0] + s.gp[1] + 1u, 4);
        s.gp[0] = s.flags.right(s.gp[0], 8u, 4, true);
        s.flags.logic(s.gp[0] & 0x800000u, 4);
        if (!s.flags.zf) break;
    }
    s.flags.minus(s.gp[0], 0xffffffffu, 4);
    s.gp[7] = s.pop();
    s.gp[6] = s.pop();
    if (s.flags.zf) {
        s.gp[0] = s.flags.logic(s.gp[0] | 0xffffffffu, 4);
        s.pop();
        return 0x14ce2au;
    }
    s.gp[0] = s.flags.logic(s.gp[0] & 0x7fffffu, 4);
    s.pop();
    return 0x14ce26u;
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
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 12u || (top & 3u) || top - 12u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word leaf{};
        if (!owner_.bank.try_write_extent(top - 12u, 12u) ||
            !preflight(owner_.bank, req.gp[0], req.gp[1], req.gp[2], leaf)) {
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
        owner_.cursor = execute(s);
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
} // namespace halo2::native_frame_bsp_point_leaf
