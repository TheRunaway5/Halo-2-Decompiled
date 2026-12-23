#pragma once
// Boundary adapter for user profile slots reset loop, 192380
// (native_tu15_ui_script_startup_reset_user_profile_slots_systems.hpp).
// ABI: void -> clears profile table, resets each controller slot, tail-calls 19E0AB.
#include "ui/native_tu15_ui_script_startup_reset_user_profile_slots_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_reset_user_profile_slots_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_reset_user_profile_slots;
using Access = logic::ui_script_startup_reset_user_profile_slots::Access;
using Outcome = logic::ui_script_startup_reset_user_profile_slots::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_RESET_USER_PROFILE_SLOTS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_RESET_USER_PROFILE_SLOTS"); return v; }
enum Branch : unsigned { reset_forward, reset_backward, branch_count };
static_assert(unsigned(Outcome::reset_backward) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup reset user profile slots"}; return v; }

inline constexpr std::uint32_t sites[]{0x192391u, 0x1923a4u, 0x1923a7u, 0x1923adu, 0x1923ceu};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::dirty_flag_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter_and_prepare_clear() {
        this->push(0x192380u, this->gp[ebx]);
        this->push(0x192381u, this->gp[esi]);
        this->push(0x192382u, this->gp[edi]);
        this->at(0x192383u);
        this->gp[ebx] = logic::kProfileTableBaseAddr;
        this->at(0x192388u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(0x19238au);
        this->gp[ecx] = logic::kProfileTableClearDwords;
        this->at(0x19238fu);
        this->gp[edi] = this->gp[ebx];
    }

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    void step_clear(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    std::uint32_t begin_slot_loop() {
        this->at(0x192393u);
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
        this->at(0x192395u);
        this->gp[edi] = this->flags.logic(this->gp[edi] | 0xffffffffu, 4);
        return this->gp[esi];
    }

    std::uint32_t compute_slot_addr(std::uint32_t slot) {
        this->at(0x192398u);
        this->gp[eax] = slot;
        this->at(0x19239au);
        this->gp[eax] = this->flags.product(this->gp[eax], logic::kProfileStrideBytes);
        this->at(0x1923a0u);
        this->gp[eax] = this->flags.plus(this->gp[eax], this->gp[ebx], 4);
        this->at(0x1923a2u);
        this->gp[edx] = slot;
        return this->gp[eax];
    }

    void call_slot_resets(std::uint32_t slot) {
        this->call(0x1923b3u, 0x1923b8u, logic::kResetPlayerUiTableTarget,
                   [&](State &v) { route(v, logic::kResetPlayerUiTableTarget, 0x1923b3u, false); });
        this->at(0x1923b8u);
        this->gp[eax] = slot;
        this->call(0x1923bau, 0x1923bfu, logic::kResetProfileRuntimeTarget,
                   [&](State &v) { route(v, logic::kResetProfileRuntimeTarget, 0x1923bau, false); });
        this->at(0x1923bfu);
        this->gp[eax] = slot;
        this->call(0x1923c1u, 0x1923c6u, logic::kNextControllerSlotTarget,
                   [&](State &v) { route(v, logic::kNextControllerSlotTarget, 0x1923c1u, false); });
    }

    bool next_slot_and_continue(std::uint32_t &slot) {
        this->at(0x1923c6u);
        this->gp[esi] = this->gp[eax];
        slot = this->gp[esi];
        this->at(0x1923c8u);
        this->flags.minus(slot, this->gp[edi], 4);
        this->at(0x1923cau);
        return !this->flags.zf;
    }

    void pop_loop_regs() {
        this->gp[edi] = this->pop(0x1923ccu);
        this->gp[esi] = this->pop(0x1923cdu);
    }

    void tail_call_init_streams() {
        this->gp[ebx] = this->pop(0x1923d5u);
        this->at(0x1923d6u);
        this->enter(logic::kInitSavedGameStreamsTarget,
                    [&](State &v) { route(v, logic::kInitSavedGameStreamsTarget, 0x1923d6u, true); });
        this->publish(0x1923d6u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_reset_user_profile_slots::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x192380u, 0x1923d6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_reset_user_profile_slots_detail
