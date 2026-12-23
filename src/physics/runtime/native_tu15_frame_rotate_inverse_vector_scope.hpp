#pragma once

#include "physics/runtime/native_tu15_frame_rotate_inverse_vector.hpp"
#include "physics/runtime/native_tu15_world_leaves_systems.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_rotate_inverse_vector {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame rotate inverse vector: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_ROTATE_INVERSE_VECTOR", "HALO2_REFERENCE_ROTATE_INVERSE_VECTOR",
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
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high - 8u ||
            out_ptr > 0xffffffffu - 15u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word rot_ptr{}, vec_ptr{};
        if (!owner_.bank.try_write_extent(top - 8u, 8u) ||
            !owner_.bank.try_write_extent(out_ptr, 16u) ||
            !try_u32(top, rot_ptr) ||
            !try_u32(top + 4u, vec_ptr) ||
            rot_ptr > 0xffffffffu - 47u || vec_ptr > 0xffffffffu - 15u ||
            !owner_.bank.try_read_view(rot_ptr, 48u) ||
            !owner_.bank.try_read_view(vec_ptr, 16u)) {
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
        s.push(0x2e47b0u, s.gp[5]);
        s.gp[5] = s.gp[4];
        s.gp[4] = s.flags.logic(s.gp[4] & 0xfffffff0u, 4);
        namespace logic = halo2::native_world_leaves;
        logic::havok_rotation::Rotation rot{};
        rot.column[2] = physics_step_detail::v(s.memory, rot_ptr + 0x20u);
        rot.column[1] = physics_step_detail::v(s.memory, rot_ptr + 0x10u);
        rot.column[0] = physics_step_detail::v(s.memory, rot_ptr);
        const __m128 vec = physics_step_detail::v(s.memory, vec_ptr);
        const auto res = logic::havok_rotation::rotate_inverse(rot, vec);
        physics_step_detail::vw(s.memory, s.observe, 0x2e4816u, out_ptr, res.value);
        s.gp[0] = vec_ptr;
        s.gp[4] = s.gp[5];
        s.gp[5] = s.pop();
        const auto c = logic::lanes(res.last_column);
        s.xmm[0] = res.value;
        s.xmm[1] = res.input;
        s.xmm[2] = res.z_terms;
        s.xmm[3] = logic::splat(res.input, 0);
        s.xmm[4] = logic::vector({c[0], c[1], c[0], c[1]});
        s.xmm[5] = res.y_terms;
        s.xmm[6] = logic::splat(res.input, 2);
        s.xmm[7] = logic::vector({c[2], c[3], c[2], c[3]});
        s.pop();
        s.gp[4] += 8u;
        owner_.cursor = 0x2e481cu;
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
} // namespace halo2::native_frame_rotate_inverse_vector
