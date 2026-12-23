#pragma once

#include "physics/runtime/native_tu15_frame_seconds_to_ticks.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_seconds_to_ticks {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame seconds to ticks: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_SECONDS_TO_TICKS", "HALO2_REFERENCE_SECONDS_TO_TICKS",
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
        if (!native_motion_transfer::admit(world_, owner_, live_, s, r.cursor) ||
            std::endian::native != std::endian::little ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high - 4u ||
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
        if (time_globals > 0xfffffffcu ||
            !owner_.bank.try_read_view(time_globals + 2u, 2u) ||
            !owner_.bank.try_write_extent(top - 8u, 12u)) {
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
        s.push(0x1494f0u, s.gp[1]);
        s.gp[0] = physics_step_detail::r(s.memory, 0x51df54u, 4);
        const auto tick_rate = std::bit_cast<std::int16_t>(
            std::uint16_t(physics_step_detail::r(s.memory, s.gp[0] + 2u, 2)));
        s.gp[1] = Word(std::int32_t(tick_rate));
        s.xmm[0] = _mm_cvtsi32_ss(s.xmm[0], std::bit_cast<std::int32_t>(s.gp[1]));
        const float seconds = physics_step_detail::f(physics_step_detail::r(s.memory, s.gp[4] + 8u, 4));
        s.xmm[0] = _mm_mul_ss(s.xmm[0], _mm_set_ss(seconds));
        physics_step_detail::w(s.memory, s.observe, 0x149504u, s.gp[4] + 8u, 4,
                               physics_step_detail::u(_mm_cvtss_f32(s.xmm[0])));
        s.fp.push(physics_step_detail::ext(
            physics_step_detail::f(physics_step_detail::r(s.memory, s.gp[4] + 8u, 4))));
        s.fp.status &= ~0x200u;
        physics_step_detail::w(s.memory, s.observe, 0x14950eu, s.gp[4], 4,
                               physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();
        s.gp[0] = physics_step_detail::r(s.memory, s.gp[4], 4);
        s.gp[1] = s.pop();
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0x149515u;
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
} // namespace halo2::native_frame_seconds_to_ticks
