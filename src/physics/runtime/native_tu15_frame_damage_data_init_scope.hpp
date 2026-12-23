#pragma once

#include "physics/runtime/native_tu15_frame_damage_data_init.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_damage_data_init {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame damage data init: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_DAMAGE_DATA_INIT", "HALO2_REFERENCE_DAMAGE_DATA_INIT",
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
    bool invoke(State &s, Request r) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = r.gp[4];
        const Word dst = r.gp[2];
        if (!native_motion_transfer::admit(world_, owner_, live_, s, r.cursor) ||
            std::endian::native != std::endian::little ||
            (s.other_flags & 0x400u) ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high - 4u ||
            dst > 0xffffffffu - 0x87u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        // Reject stack-frame aliasing with destination struct.
        if (dst < top + 4u && top - 8u < dst + 0x88u) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 8u, 12u) ||
            !owner_.bank.try_write_extent(dst, 0x88u) ||
            !owner_.bank.try_read_view(0x46a0d0u, 4u) ||
            !owner_.bank.try_read_view(0x48a0b0u, 2u) ||
            !owner_.bank.try_read_view(0x474c24u, 2u)) {
            if (stats) ++stats->policy;
            return false;
        }
        s.gp = r.gp;
        s.flags.cf = r.flags.cf;
        s.flags.pf = r.flags.pf;
        s.flags.af = r.flags.af;
        s.flags.zf = r.flags.zf;
        s.flags.sf = r.flags.sf;
        s.flags.of = r.flags.of;
        owner_.cursor = r.site;
        s.push(r.site, r.resume);
        using physics_step_detail::f;
        using physics_step_detail::u;
        using physics_step_detail::w;
        constexpr auto rd = [](const auto &mem, Word addr, unsigned bytes = 4) {
            return physics_step_detail::r(mem, addr, bytes);
        };
        s.xmm[0] = _mm_set_ss(f(rd(s.memory, 0x46a0d0u, 4)));
        s.push(0xd8bb8u, s.gp[7]);
        s.gp[0] = s.flags.logic(0u, 4);
        s.gp[1] = 0x22u;
        s.gp[7] = s.gp[2];
        while (s.gp[1]) {
            w(s.memory, s.observe, 0xd8bc2u, s.gp[7], 4, s.gp[0]);
            s.gp[7] += 4u;
            --s.gp[1];
        }
        s.gp[0] = rd(s.memory, s.gp[4] + 8u, 4);
        w(s.memory, s.observe, 0xd8bc8u, s.gp[2], 4, s.gp[0]);
        s.set(1, rd(s.memory, 0x48a0b0u, 2), 2, 0);
        w(s.memory, s.observe, 0xd8bd1u, s.gp[2] + 0x7cu, 2, s.reg(1, 2, 0));
        s.set(1, rd(s.memory, 0x474c24u, 2), 2, 0);
        s.gp[0] = s.flags.logic(s.gp[0] | 0xffffffffu, 4);
        w(s.memory, s.observe, 0xd8bdfu, s.gp[2] + 0xcu, 4, s.gp[0]);
        w(s.memory, s.observe, 0xd8be2u, s.gp[2] + 0x8u, 4, s.gp[0]);
        w(s.memory, s.observe, 0xd8be5u, s.gp[2] + 0x10u, 2, s.reg(0, 2, 0));
        w(s.memory, s.observe, 0xd8be9u, s.gp[2] + 0x14u, 4, s.gp[0]);
        w(s.memory, s.observe, 0xd8becu, s.gp[2] + 0x1cu, 4, s.gp[0]);
        w(s.memory, s.observe, 0xd8befu, s.gp[2] + 0x20u, 2, s.reg(0, 2, 0));
        w(s.memory, s.observe, 0xd8bf3u, s.gp[2] + 0x22u, 2, s.reg(1, 2, 0));
        w(s.memory, s.observe, 0xd8bf7u, s.gp[2] + 0x18u, 4, s.gp[0]);
        const Word one = u(_mm_cvtss_f32(s.xmm[0]));
        w(s.memory, s.observe, 0xd8bfau, s.gp[2] + 0x54u, 4, one);
        w(s.memory, s.observe, 0xd8bffu, s.gp[2] + 0x58u, 4, one);
        w(s.memory, s.observe, 0xd8c04u, s.gp[2] + 0x5cu, 4, one);
        w(s.memory, s.observe, 0xd8c09u, s.gp[2] + 0x7eu, 2, s.reg(0, 2, 0));
        w(s.memory, s.observe, 0xd8c0du, s.gp[2] + 0x84u, 1, 0u);
        s.gp[7] = s.pop();
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0xd8c15u;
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
} // namespace halo2::native_frame_damage_data_init
