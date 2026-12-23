#pragma once
// Boundary adapter for UI screen runtime state reset, 13BC32
// (native_tu15_ui_script_startup_reset_ui_screen_state_systems.hpp).
// ABI: void -> resets *0x51DF4C screen state, calls 231048, tail-calls 13D710.
#include "ui/native_tu15_ui_script_startup_reset_ui_screen_state_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <xmmintrin.h>

namespace halo2::native_ui_script_startup_reset_ui_screen_state_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_reset_ui_screen_state;
using Access = logic::ui_script_startup_reset_ui_screen_state::Access;
using Outcome = logic::ui_script_startup_reset_ui_screen_state::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_RESET_UI_SCREEN_STATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_RESET_UI_SCREEN_STATE"); return v; }
enum Branch : unsigned { reset_forward, reset_backward, branch_count };
static_assert(unsigned(Outcome::reset_backward) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup reset UI screen state"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x13bc32u, 0x13bc38u, 0x13bc4au, 0x13bc4cu, 0x13bc54u, 0x13bc64u, 0x13bc6cu,
    0x13bc74u, 0x13bc7au, 0x13bc81u, 0x13bc88u, 0x13bc8fu, 0x13bca0u, 0x13bca2u,
    0x13bca7u, 0x13bcabu, 0x13bcbcu, 0x13bcbdu, 0x13bcbeu, 0x13bcbfu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::fade_slot_3_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::state_ptr_r) {
            this->gp[edx] = v;
        } else if (a == Access::fade_const_r || a == Access::scale_const_r) {
            this->s.xmm[0] = _mm_set_ss(physics_world_runtime_detail::f(v));
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    void prepare_state_clear(std::uint32_t state) {
        this->push(0x13bc40u, this->gp[ebx]);
        this->push(0x13bc41u, this->gp[esi]);
        this->push(0x13bc42u, this->gp[edi]);
        this->push(0x13bc43u, logic::kStateClearDwords);
        this->gp[ecx] = this->pop(0x13bc45u);
        this->at(0x13bc46u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(0x13bc48u);
        this->gp[edi] = state;
    }

    void step_rep_stosd(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    std::uint32_t zero_xmm_and_mark_invalid() {
        this->at(0x13bc5cu);
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->at(0x13bc5fu);
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        this->push(0x13bc62u, logic::kChannelCount);
        return physics_world_runtime_detail::u(_mm_cvtss_f32(this->s.xmm[0]));
    }

    std::uint32_t begin_channels(std::uint32_t state) {
        this->at(0x13bc96u);
        this->gp[esi] = state + 4u;
        this->gp[ebx] = this->pop(0x13bc99u);
        return this->gp[esi];
    }

    std::uint32_t prepare_channel_tail(std::uint32_t cursor) {
        this->push(0x13bc9au, logic::kChannelTailClearDwords);
        this->at(0x13bc9cu);
        this->gp[edi] = cursor + 0x4cu;
        this->gp[ecx] = this->pop(0x13bc9fu);
        return this->gp[edi];
    }

    bool advance_channel(std::uint32_t &cursor) {
        this->at(0x13bcaeu);
        this->gp[esi] = this->flags.plus(this->gp[esi], logic::kChannelStrideBytes, 4);
        cursor = this->gp[esi];
        this->at(0x13bcb1u);
        this->gp[ebx] = this->flags.increment(this->gp[ebx], 4, true);
        this->at(0x13bcb2u);
        return !this->flags.zf;
    }

    std::uint32_t begin_fade_slots(std::uint32_t state) {
        this->at(0x13bcb4u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(0x13bcb6u);
        this->gp[edi] = state + std::uint32_t(offsetof(logic::UiScreenRuntimeState, fade_slots));
        return this->gp[edi];
    }

    void set_edi(std::uint32_t addr) { this->gp[edi] = addr; }

    void call_camera_reset_and_tail_slots() {
        this->call(0x13bcc0u, 0x13bcc5u, logic::kResetCameraTransitionTarget,
                   [&](State &v) { route(v, logic::kResetCameraTransitionTarget, 0x13bcc0u, false); });
        this->gp[edi] = this->pop(0x13bcc5u);
        this->gp[esi] = this->pop(0x13bcc6u);
        this->gp[ebx] = this->pop(0x13bcc7u);
        this->at(0x13bcc8u);
        this->enter(logic::kResetAllSlotsTarget,
                    [&](State &v) { route(v, logic::kResetAllSlotsTarget, 0x13bcc8u, true); });
        this->publish(0x13bcc8u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_reset_ui_screen_state::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x13bc32u, 0x13bcc8u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_reset_ui_screen_state_detail
