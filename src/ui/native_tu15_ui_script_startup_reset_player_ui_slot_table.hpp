#pragma once
// Boundary adapter for per-player UI slot table reset, 59670
// (native_tu15_ui_script_startup_reset_player_ui_slot_table_systems.hpp).
// ABI: edx = player_index, RET 0.
#include "ui/native_tu15_ui_script_startup_reset_player_ui_slot_table_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_reset_player_ui_slot_table_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_reset_player_ui_slot_table;
using Access = logic::ui_script_startup_reset_player_ui_slot_table::Access;
using Outcome = logic::ui_script_startup_reset_player_ui_slot_table::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_RESET_PLAYER_UI_SLOT_TABLE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_RESET_PLAYER_UI_SLOT_TABLE"); return v; }
enum Branch : unsigned { cleared_forward, cleared_backward, branch_count };
static_assert(unsigned(Outcome::cleared_backward) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup reset player UI slot table"}; return v; }

inline constexpr std::uint32_t sites[]{0x59679u, 0x59689u, 0x5969bu, 0x5969du};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::footer_id_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter() {
        this->push(0x59670u, this->gp[edi]);
        this->at(0x59671u);
        this->gp[edi] = this->gp[edx];
    }

    std::uint32_t player_index() const { return this->gp[edx]; }

    std::uint32_t compute_slot_offset(std::uint32_t idx) {
        this->at(0x59673u);
        this->gp[edi] = this->flags.product(idx, logic::kSlotStrideBytes);
        return this->gp[edi];
    }

    std::uint32_t advance_to_entry_base(std::uint32_t offset) {
        this->at(0x59683u);
        this->gp[edi] = this->flags.plus(offset, logic::kPlayerSlotTableBaseAddr, 4);
        return this->gp[edi];
    }

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    void prepare_clear_loop() {
        this->at(0x59694u);
        this->gp[ecx] = logic::kSlotDwordCount;
        this->at(0x59699u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    void step_clear(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    void finish() {
        this->gp[edi] = this->pop(0x596a8u);
        this->ret(0x596a9u, 0u);
        this->publish(0x596a9u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_reset_player_ui_slot_table::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x59670u, 0x596a9u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ui_script_startup_reset_player_ui_slot_table_detail
