#pragma once

#include "physics/runtime/native_tu15_frame_cluster_recent.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_cluster_recent {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame cluster recent: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_CLUSTER_RECENT", "HALO2_REFERENCE_CLUSTER_RECENT",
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
        const Word cluster = req.gp[2];
        if (!native_motion_transfer::admit(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 12u || (top & 3u) || top - 12u < owner_.low || top > owner_.high ||
            cluster > 0xffffffffu - 0x13u ||
            s.fp.top > 7 || s.fp.count >= 8 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word time_globals = 0u;
        {
            const auto view = owner_.bank.try_read_view(0x51df54u, 4u);
            if (!view || view->size() != 4u) {
                if (stats) ++stats->policy;
                return false;
            }
            std::memcpy(&time_globals, view->data(), 4u);
        }
        if (time_globals > 0xffffffffu - 0xbu ||
            !owner_.bank.try_write_extent(top - 12u, 12u) ||
            !owner_.bank.try_read_view(time_globals + 2u, 10u) ||
            !owner_.bank.try_read_view(0x46a238u, 4u) ||
            !owner_.bank.try_read_view(cluster + 0x10u, 4u)) {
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
        s.gp[4] = s.flags.minus(s.gp[4], 8u, 4);
        s.gp[1] = time_globals;
        s.gp[0] = r(s.memory, time_globals + 8u, 4);
        const auto rate = std::bit_cast<std::int16_t>(std::uint16_t(r(s.memory, time_globals + 2u, 2)));
        s.gp[1] = Word(std::int32_t(rate));
        s.xmm[0] = _mm_cvtsi32_ss(s.xmm[0], std::bit_cast<std::int32_t>(s.gp[1]));
        s.xmm[0] = _mm_mul_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x46a238u, 4))));
        w(s.memory, s.observe, 0x1d80bcu, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
        s.fp.push(ext(f(r(s.memory, s.gp[4], 4))));
        w(s.memory, s.observe, 0x1d80c4u, s.gp[4] + 4u, 4,
          physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();
        s.gp[1] = r(s.memory, cluster + 0x10u, 4);
        s.gp[2] = r(s.memory, s.gp[4] + 4u, 4);
        s.gp[0] = s.flags.minus(s.gp[0], s.gp[1], 4);
        s.gp[1] = s.flags.logic(0u, 4);
        s.flags.minus(s.gp[0], s.gp[2], 4);
        s.set(1, s.flags.sf != s.flags.of, 1, 0);
        s.set(0, s.reg(1, 1, 0), 1, 0);
        s.gp[4] = s.flags.plus(s.gp[4], 8u, 4);
        s.pop();
        owner_.cursor = 0x1d80ddu;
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
} // namespace halo2::native_frame_cluster_recent
