#pragma once
// Boundary adapter for resetting a profile slot runtime block, 193B63
// (native_tu15_ui_script_startup_reset_profile_slot_runtime_systems.hpp).
// ABI: eax = slot_index, RET 0.
#include "ui/native_tu15_ui_script_startup_reset_profile_slot_runtime_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_reset_profile_slot_runtime_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_reset_profile_slot_runtime;
using Access = logic::ui_script_startup_reset_profile_slot_runtime::Access;
using Outcome = logic::ui_script_startup_reset_profile_slot_runtime::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_RESET_PROFILE_SLOT_RUNTIME"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_RESET_PROFILE_SLOT_RUNTIME"); return v; }
enum Branch : unsigned { no_session_forward, no_session_backward, released_session_forward, released_session_backward, branch_count };
static_assert(unsigned(Outcome::released_session_backward) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup reset profile slot runtime"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x193b7bu, 0x193b88u, 0x193b88u, 0x193b93u, 0x193b93u, 0x193b99u, 0x193ba0u,
    0x193ba1u, 0x193ba2u, 0x193ba3u, 0x193ba3u, 0x193ba8u, 0x193baeu, 0x193bb4u, 0x193bbbu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::field_c70_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::session_handle_r) this->gp[edx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t enter_and_reset_payload() {
        this->push(0x193b63u, this->gp[esi]);
        this->push(0x193b64u, this->gp[edi]);
        this->at(0x193b65u);
        this->gp[edi] = this->gp[eax];
        this->at(0x193b67u);
        this->gp[esi] = this->gp[edi];
        this->at(0x193b69u);
        this->gp[esi] = this->flags.product(this->gp[esi], logic::kProfileStrideBytes);
        this->push(0x193b6fu, this->gp[edi]);
        this->at(0x193b70u);
        this->gp[esi] = this->flags.plus(this->gp[esi], logic::kProfileTableBaseAddr, 4);
        this->call(0x193b76u, 0x193b7bu, logic::kResetPayloadTarget,
                   [&](State &v) { route(v, logic::kResetPayloadTarget, 0x193b76u, false); });
        return this->gp[esi];
    }

    bool compare_session_valid(std::uint32_t sess) {
        this->at(0x193b7eu);
        this->flags.minus(sess, logic::kInvalidHandle, 4);
        this->at(0x193b81u);
        return !this->flags.zf;
    }

    void call_release_session() {
        this->call(0x193b83u, 0x193b88u, logic::kReleaseSessionHandleTarget,
                   [&](State &v) { route(v, logic::kReleaseSessionHandleTarget, 0x193b83u, false); });
    }

    void call_clear_emblem() {
        this->at(0x193b8cu);
        this->gp[eax] = this->gp[edi];
        this->call(0x193b8eu, 0x193b93u, logic::kClearEmblemTarget,
                   [&](State &v) { route(v, logic::kClearEmblemTarget, 0x193b8eu, false); });
    }

    std::uint32_t or_invalid(std::uint32_t cur) {
        return this->flags.logic(cur | logic::kInvalidHandle, 4);
    }

    void zero_ecx() {
        this->at(0x193b97u);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
    }

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    std::uint32_t begin_state_words(std::uint32_t dst) {
        this->at(0x193b9bu);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(0x193b9du);
        this->gp[edi] = dst;
        return dst;
    }

    void set_edi(std::uint32_t addr) { this->gp[edi] = addr; }
    void pop_edi() { this->gp[edi] = this->pop(0x193ba7u); }

    void finish() {
        this->gp[esi] = this->pop(0x193bc1u);
        this->ret(0x193bc2u, 0u);
        this->publish(0x193bc2u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_reset_profile_slot_runtime::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x193b63u, 0x193bc2u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_reset_profile_slot_runtime_detail
