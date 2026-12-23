#pragma once
// Boundary adapter for portal visibility mode classifier, 30D80
// (native_tu15_light_portal_visibility_mode_systems.hpp).
// ABI: __stdcall(bool arg1=[ESP+4], bool arg2=[ESP+8]), RET 8.
// HALO2_REFERENCE_LIGHT_PORTAL_VISIBILITY_MODE=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_VISIBILITY_MODE=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_visibility_mode_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_light_portal_visibility_mode_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_visibility_mode;
using Outcome = logic::light_portal_visibility_mode::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_VISIBILITY_MODE");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_VISIBILITY_MODE");
    return v;
}
enum Branch : unsigned {
    mode_1_bit0,
    mode_4_state_flag,
    mode_0_bit1_override,
    mode_2_bit2_override,
    mode_3_default,
    branch_count,
};
static_assert(unsigned(Outcome::mode_3_default) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal visibility mode"}; return v; }

template<class State>
struct Adapter : Port<State> {
    std::uint32_t ret_pc = 0x30dd3u;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    bool check_mode_bit0() {
        this->gp[eax] = this->read(0x30d80u, logic::globals::kModeFlags, 4);
        this->flags.logic((this->gp[eax] & 0xffu) & 1u, 1);
        return !this->flags.zf;
    }

    void return_mode_1() {
        this->gp[eax] = 1u;
        ret_pc = 0x30d8eu;
    }

    bool check_state_override() {
        this->gp[ecx] = this->read(0x30d91u, logic::globals::kStatePtr, 4);
        const std::uint32_t b = this->read(0x30d97u, this->gp[ecx], 1);
        this->flags.logic(b & logic::kStateOverrideMask, 1);
        return !this->flags.zf;
    }

    void return_mode_4() {
        this->gp[eax] = 4u;
        ret_pc = 0x30da1u;
    }

    bool check_bit1_and_arg1() {
        this->gp[edx] = this->flags.right(this->gp[eax], 1u, 4, false);
        this->flags.logic((this->gp[edx] & 0xffu) & 1u, 1);
        if (this->flags.zf) return false;
        set_low_byte(this->gp[ecx], this->read(0x30dadu, this->gp[esp] + 4u, 1));
        this->flags.logic(this->gp[ecx] & 0xffu, 1);
        return !this->flags.zf;
    }

    void return_mode_0() {
        this->gp[eax] = this->flags.logic(0u, 4);
        ret_pc = 0x30db7u;
    }

    bool check_bit2_and_arg2() {
        this->gp[eax] = this->flags.right(this->gp[eax], 2u, 4, false);
        this->flags.logic((this->gp[eax] & 0xffu) & 1u, 1);
        if (this->flags.zf) return false;
        set_low_byte(this->gp[eax], this->read(0x30dc1u, this->gp[esp] + 8u, 1));
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        this->gp[eax] = 2u;
        return !this->flags.zf;
    }

    void set_mode_3() {
        this->gp[eax] = 3u;
    }

    void run() {
        const auto outcome = logic::light_portal_visibility_mode::classify(*this);
        this->reached(unsigned(outcome));
        this->ret(ret_pc, 8u);
        this->publish(ret_pc);
    }
};

template<class State, class Reference>
inline bool bridge(State &s, Reference &&reference) {
    return run_owner(
        s, 0x30d80u, 0x30dd3u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>{v, c, t};
        });
}
} // namespace halo2::native_light_portal_visibility_mode_detail
