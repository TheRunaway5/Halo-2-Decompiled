#pragma once
// Boundary adapter for cinematic start state transition, 13EAD0
// (native_tu15_cinematic_start_state_apply_systems.hpp).
// ABI: void -> void (RET 0).
// HALO2_REFERENCE_CINEMATIC_START_STATE_APPLY=1 restores the translated body.
// HALO2_VERIFY_CINEMATIC_START_STATE_APPLY=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_cinematic_start_state_apply_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_cinematic_start_state_apply_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_cinematic_start_state_apply;
using Access = logic::cinematic_start_state_apply::Access;
using Outcome = logic::cinematic_start_state_apply::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CINEMATIC_START_STATE_APPLY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CINEMATIC_START_STATE_APPLY"); return v; }
enum Branch : unsigned { started, branch_count };
static_assert(unsigned(Outcome::started) == Branch::started);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Cinematic start state apply"}; return v; }

template<class State, class ClearProj> struct Adapter : Port<State> {
    ClearProj clear_proj;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, ClearProj cp)
        : Port<State>(s, c, t, {}), clear_proj(cp) {}

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::hud_ptr_read: return 0x13ead0u;
        case Access::ai_ptr_read: return 0x13ead5u;
        case Access::hud_flag81_write: return 0x13eadeu;
        case Access::hud_flag80_write: return 0x13eae4u;
        case Access::players_ptr_read: return 0x13eaeau;
        case Access::players_flag06_write: return 0x13eaefu;
        case Access::cinematic_ptr_read: return 0x13eaf2u;
        case Access::ai_flag20_write: return 0x13eaf7u;
        case Access::cinematic_flag04_write: return 0x13eafbu;
        case Access::cinematic_flag05_write: return 0x13eafeu;
        case Access::subtitle_ptr_read: return 0x13eb06u;
        case Access::game_options_ptr_read: return 0x13eb0cu;
        case Access::sound_ptr_read: return 0x13eb11u;
        case Access::subtitle_flag00_write: return 0x13eb17u;
        case Access::options_flag11f8_write: return 0x13eb19u;
        case Access::sound_flag240_write: return 0x13eb1fu;
        case Access::skip_flag_write: return 0x13eb25u;
        }
        return 0x13ead0u;
    }

    void push_ebx_set_one() {
        this->push(0x13eadbu, this->gp[ebx]);
        this->gp[ebx] = (this->gp[ebx] & 0xffffff00u) | 1u;
    }

    void call_clear_projectiles(std::uint32_t target) {
        this->call(0x13eb01u, 0x13eb06u, target, clear_proj);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::hud_ptr_read:
        case Access::players_ptr_read:
        case Access::cinematic_ptr_read:
        case Access::game_options_ptr_read:
            this->gp[eax] = value; break;
        case Access::ai_ptr_read:
        case Access::sound_ptr_read:
            this->gp[ecx] = value; break;
        case Access::subtitle_ptr_read:
            this->gp[edx] = value; break;
        default: break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->gp[ebx] = this->pop(0x13eb2cu);
        this->ret(0x13eb2du, 0u);
        this->publish(0x13eb2du);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::cinematic_start_state_apply::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class ClearProj>
bool bridge(State &s, Reference reference, ClearProj clear_proj) {
    return run_owner(s, 0x13ead0u, 0x13eb2du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, ClearProj>(v, c, t, clear_proj);
        });
}
} // namespace halo2::native_cinematic_start_state_apply_detail
