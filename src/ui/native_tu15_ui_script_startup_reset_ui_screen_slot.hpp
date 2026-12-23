#pragma once
// Boundary adapter for resetting a single UI screen slot, 13D722
// (native_tu15_ui_script_startup_reset_ui_screen_slot_systems.hpp).
// ABI: edx = slot_index, RET 0.
#include "ui/native_tu15_ui_script_startup_reset_ui_screen_slot_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_reset_ui_screen_slot_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_reset_ui_screen_slot;
using Access = logic::ui_script_startup_reset_ui_screen_slot::Access;
using Outcome = logic::ui_script_startup_reset_ui_screen_slot::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_RESET_UI_SCREEN_SLOT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_RESET_UI_SCREEN_SLOT"); return v; }
enum Branch : unsigned { reset_forward, reset_backward, branch_count };
static_assert(unsigned(Outcome::reset_backward) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup reset UI screen slot"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x13d739u, 0x13d73fu, 0x13d741u, 0x13d747u, 0x13d74du, 0x13d753u, 0x13d759u, 0x13d75fu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::id_18_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t scale_slot_index() {
        this->at(0x13d722u);
        this->gp[edx] = this->flags.product(this->gp[edx], logic::kSlotStrideBytes);
        return this->gp[edx];
    }

    std::uint32_t enter_and_prepare(std::uint32_t slot) {
        this->push(0x13d728u, this->gp[esi]);
        this->push(0x13d729u, this->gp[edi]);
        this->at(0x13d72au);
        this->gp[esi] = slot;
        this->at(0x13d730u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(0x13d732u);
        this->gp[edi] = slot;
        this->at(0x13d734u);
        this->gp[ecx] = logic::kSlotDwordCount;
        return slot;
    }

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    void step_clear(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    void mark_invalid_and_pop_edi() {
        this->at(0x13d73bu);
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        this->gp[edi] = this->pop(0x13d73eu);
    }

    void finish() {
        this->gp[esi] = this->pop(0x13d765u);
        this->ret(0x13d766u, 0u);
        this->publish(0x13d766u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_reset_ui_screen_slot::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x13d722u, 0x13d766u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ui_script_startup_reset_ui_screen_slot_detail
