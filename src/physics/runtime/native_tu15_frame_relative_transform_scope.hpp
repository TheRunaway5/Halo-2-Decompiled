#pragma once

#include "physics/runtime/native_tu15_frame_relative_transform.hpp"
#include "physics/runtime/native_tu15_world_leaves_systems.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_relative_transform {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame relative transform: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_RELATIVE_TRANSFORM", "HALO2_REFERENCE_RELATIVE_TRANSFORM",
                "HALO2_REFERENCE_WORLD_LEAVES", "HALO2_VERIFY_WORLD_LEAVES",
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
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word out_ptr = req.gp[1];
        if (!native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 36u || (top & 3u) || top - 36u < owner_.low || top > owner_.high - 8u ||
            out_ptr > 0xffffffffu - 63u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word a_ptr{}, b_ptr{};
        if (!owner_.bank.try_write_extent(top - 36u, 36u) ||
            !owner_.unwatched(owner_.receipts, top - 36u, 36u) ||
            !owner_.bank.try_write_extent(out_ptr, 64u) ||
            !owner_.unwatched(owner_.receipts, out_ptr, 64u) ||
            !try_u32(top, a_ptr) ||
            !try_u32(top + 4u, b_ptr) ||
            a_ptr > 0xffffffffu - 63u || b_ptr > 0xffffffffu - 63u ||
            !owner_.bank.try_read_view(a_ptr, 64u) ||
            !owner_.bank.try_read_view(b_ptr, 64u)) {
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
        s.push(0x2e4550u, s.gp[5]);
        s.gp[5] = s.gp[4];
        s.gp[4] = s.flags.minus(s.flags.logic(s.gp[4] & 0xfffffff0u, 4), 8u, 4);
        s.push(0x2e457fu, s.gp[6]);
        s.push(0x2e4591u, s.gp[7]);
        namespace logic = halo2::native_world_leaves;
        logic::havok_rotation::Rotation rot{};
        rot.column[2] = physics_step_detail::v(s.memory, a_ptr + 0x20u);
        rot.column[0] = physics_step_detail::v(s.memory, a_ptr);
        rot.column[1] = physics_step_detail::v(s.memory, a_ptr + 0x10u);
        for (Word row = 0; row < 4u; ++row) {
            const __m128 val = physics_step_detail::v(s.memory, b_ptr + row * 16u);
            physics_step_detail::vw(s.memory, s.observe, 0x2e45b0u, out_ptr + row * 16u,
                                    logic::havok_rotation::rotate_inverse(rot, val).value);
        }
        // Re-read a in case out overlaps a (exact original order: col2, trans, col0, col1).
        logic::havok_rotation::Rotation again{};
        again.column[2] = physics_step_detail::v(s.memory, a_ptr + 0x20u);
        const __m128 a_trans = physics_step_detail::v(s.memory, a_ptr + 0x30u);
        again.column[0] = physics_step_detail::v(s.memory, a_ptr);
        again.column[1] = physics_step_detail::v(s.memory, a_ptr + 0x10u);
        const __m128 rot_b_t = physics_step_detail::v(s.memory, out_ptr + 0x30u);
        const auto rot_a_t = logic::havok_rotation::rotate_inverse(again, a_trans);
        const __m128 final_t = logic::sse::subtract(rot_b_t, rot_a_t.value);
        s.gp[7] = s.pop();
        physics_step_detail::vw(s.memory, s.observe, 0x2e463du, out_ptr + 0x30u, final_t);
        s.gp[0] = b_ptr + 0x40u;
        s.gp[2] = a_ptr;
        s.flags.plus(b_ptr + 0x30u, 0x10u, 4);
        s.flags.increment(1u, 4, true);
        s.gp[6] = s.pop();
        s.gp[4] = s.gp[5];
        s.gp[5] = s.pop();
        const auto c = logic::lanes(rot_a_t.last_column);
        s.xmm[0] = rot_a_t.value;
        s.xmm[1] = final_t;
        s.xmm[2] = rot_a_t.z_terms;
        s.xmm[3] = logic::splat(rot_a_t.input, 0);
        s.xmm[4] = logic::vector({c[0], c[1], c[0], c[1]});
        s.xmm[5] = rot_a_t.y_terms;
        s.xmm[6] = logic::splat(rot_a_t.input, 2);
        s.xmm[7] = logic::vector({c[2], c[3], c[2], c[3]});
        s.pop();
        s.gp[4] += 8u;
        owner_.cursor = 0x2e4645u;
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
} // namespace halo2::native_frame_relative_transform
