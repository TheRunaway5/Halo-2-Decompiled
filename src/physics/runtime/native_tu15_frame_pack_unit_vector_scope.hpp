#pragma once

#include "physics/runtime/native_tu15_frame_pack_unit_vector.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_pack_unit_vector {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame pack unit vector: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_PACK_UNIT_VECTOR", "HALO2_REFERENCE_PACK_UNIT_VECTOR",
                "HALO2_REFERENCE_UPDATE_COMMON", "HALO2_VERIFY_UPDATE_COMMON",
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
        const Word vec = req.gp[0];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 20u || (top & 3u) || top - 20u < owner_.low || top > owner_.high ||
            vec > 0xffffffffu - 11u ||
            s.fp.top > 7 || s.fp.count >= 8 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 20u, 20u) ||
            !owner_.bank.try_read_view(vec, 12u) ||
            !owner_.bank.try_read_view(0x46a0d0u, 4u) ||
            !owner_.bank.try_read_view(0x46a0dcu, 4u) ||
            !owner_.bank.try_read_view(0x46a338u, 8u)) {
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
        using physics_step_detail::ext;
        using physics_step_detail::f;
        using physics_step_detail::r;
        using physics_step_detail::u;
        using physics_step_detail::w;
        s.xmm[3] = _mm_set_ss(f(r(s.memory, 0x46a0dcu, 4)));
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
        s.gp[4] = s.flags.minus(s.gp[4], 0x10u, 4);
        // Z component -> xmm1
        s.flags.scalar_compare(s.xmm[3], _mm_set_ss(f(r(s.memory, vec + 8u, 4))), false);
        if (!s.flags.cf && !s.flags.zf) {
            s.xmm[1] = s.xmm[3];
        } else {
            s.xmm[1] = _mm_set_ss(f(r(s.memory, vec + 8u, 4)));
            s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
            s.xmm[1] = s.xmm[0];
            if (s.flags.cf || s.flags.zf) s.xmm[1] = _mm_set_ss(f(r(s.memory, vec + 8u, 4)));
        }
        // Y component -> xmm2
        s.flags.scalar_compare(s.xmm[3], _mm_set_ss(f(r(s.memory, vec + 4u, 4))), false);
        if (!s.flags.cf && !s.flags.zf) {
            s.xmm[2] = s.xmm[3];
        } else {
            s.xmm[2] = _mm_set_ss(f(r(s.memory, vec + 4u, 4)));
            s.flags.scalar_compare(s.xmm[2], s.xmm[0], false);
            s.xmm[2] = s.xmm[0];
            if (s.flags.cf || s.flags.zf) s.xmm[2] = _mm_set_ss(f(r(s.memory, vec + 4u, 4)));
        }
        // X component -> xmm0
        s.flags.scalar_compare(s.xmm[3], _mm_set_ss(f(r(s.memory, vec, 4))), false);
        if (!s.flags.cf && !s.flags.zf) {
            s.xmm[0] = s.xmm[3];
        } else {
            s.xmm[4] = _mm_set_ss(f(r(s.memory, vec, 4)));
            s.flags.scalar_compare(s.xmm[4], s.xmm[0], false);
            if (s.flags.cf || s.flags.zf) s.xmm[0] = s.xmm[4];
        }
        // Quantize Z, Y, X via x87 integer_spill
        s.xmm[1] = _mm_sub_ss(s.xmm[1], s.xmm[3]);
        s.xmm[1] = _mm_mul_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, 0x46a338u, 4))));
        w(s.memory, s.observe, 0x18bc2fu, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[1])));
        s.fp.push(ext(f(r(s.memory, s.gp[4], 4))));
        w(s.memory, s.observe, 0x18bc37u, s.gp[4] + 4u, 4,
          physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();

        s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x46a33cu, 4)));
        s.xmm[2] = _mm_sub_ss(s.xmm[2], s.xmm[3]);
        s.xmm[2] = _mm_mul_ss(s.xmm[2], s.xmm[1]);
        w(s.memory, s.observe, 0x18bc4bu, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[2])));
        s.fp.push(ext(f(r(s.memory, s.gp[4], 4))));
        w(s.memory, s.observe, 0x18bc53u, s.gp[4] + 8u, 4,
          physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();

        s.xmm[0] = _mm_sub_ss(s.xmm[0], s.xmm[3]);
        s.xmm[0] = _mm_mul_ss(s.xmm[0], s.xmm[1]);
        w(s.memory, s.observe, 0x18bc5fu, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
        s.fp.push(ext(f(r(s.memory, s.gp[4], 4))));
        w(s.memory, s.observe, 0x18bc67u, s.gp[4] + 0xcu, 4,
          physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();

        s.gp[0] = r(s.memory, s.gp[4] + 4u, 4);
        s.gp[1] = r(s.memory, s.gp[4] + 8u, 4);
        s.gp[0] = s.flags.shift(s.gp[0], 0xbu, 4);
        s.gp[0] = s.flags.logic(s.gp[0] | s.gp[1], 4);
        s.gp[1] = r(s.memory, s.gp[4] + 0xcu, 4);
        s.gp[0] = s.flags.shift(s.gp[0], 0xbu, 4);
        s.gp[0] = s.flags.logic(s.gp[0] | s.gp[1], 4);
        s.gp[4] = s.flags.plus(s.gp[4], 0x10u, 4);
        s.pop();
        owner_.cursor = 0x18bc84u;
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
} // namespace halo2::native_frame_pack_unit_vector
