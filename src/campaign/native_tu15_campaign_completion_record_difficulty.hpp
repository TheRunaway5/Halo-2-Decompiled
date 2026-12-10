#pragma once
// Boundary adapter for campaign completion difficulty recorder, 193257
// (native_tu15_campaign_completion_record_difficulty_systems.hpp).
// ABI: esi=difficulty, stdcall(player_slot, level_index) -> void, direct children 192A41, 192AC1, RET 8.
// HALO2_REFERENCE_CAMPAIGN_COMPLETION_RECORD_DIFFICULTY=1 restores translated body.
// HALO2_VERIFY_CAMPAIGN_COMPLETION_RECORD_DIFFICULTY=1 verifies against reference.
#include "campaign/native_tu15_campaign_completion_record_difficulty_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_campaign_completion_record_difficulty_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_completion_record_difficulty;
using Access = logic::campaign_completion_record_difficulty::Access;
using Outcome = logic::campaign_completion_record_difficulty::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_COMPLETION_RECORD_DIFFICULTY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_COMPLETION_RECORD_DIFFICULTY"); return v; }
enum Branch : unsigned { invalid_difficulty_skipped, profile_unbound, already_completed_ge, recorded_new_difficulty, branch_count };
static_assert(unsigned(Outcome::recorded_new_difficulty) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign completion record difficulty"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x193265u, 0x193277u, 0x19327eu, 0x193288u, 0x19328cu, 0x19328fu, 0x193298u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_slot_push_read) + 1u);

template<class State, class LoadChild, class SaveChild>
struct Adapter : Port<State> {
    LoadChild &load_child;
    SaveChild &save_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, LoadChild &lc, SaveChild &sc)
        : Port<State>(s, c, t, {}), load_child(lc), save_child(sc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t ebp() const { return this->gp[Register::ebp]; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::arg_slot_read: this->gp[ecx] = v; break;
        case Access::arg_level_read: this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog() {
        this->push(0x193257u, this->gp[Register::ebp]);
        this->gp[Register::ebp] = this->gp[esp];
        this->gp[esp] = this->flags.minus(this->gp[esp], 0x1e4u, 4);
        return this->gp[esi];
    }
    bool check_valid_diff(std::uint32_t diff) {
        this->flags.minus(diff, 0xffffffffu, 4);
        return !this->flags.zf;
    }
    void call_load_profile(std::uint32_t) {
        this->push(0x193268u, this->gp[ebx]);
        this->gp[ebx] = this->gp[Register::ebp] + 0xfffffffcu;
        this->gp[eax] = this->gp[Register::ebp] + 0xfffffe1cu;
        this->call(0x193272u, 0x193277u, 0x192a41u, load_child);
    }
    bool check_handle_valid_and_pop_ebx(std::uint32_t hdl) {
        this->flags.minus(hdl, 0xffffffffu, 4);
        this->gp[ebx] = this->pop(0x19327bu);
        return !this->flags.zf;
    }
    std::uint32_t compute_level_slot_addr(std::uint32_t level) {
        this->gp[eax] = 0xffffff08u + this->gp[Register::ebp] + level * 4u;
        return this->gp[eax];
    }
    bool is_higher_difficulty(std::uint32_t prev_diff, std::uint32_t diff) {
        this->flags.minus(prev_diff, diff, 4);
        return this->flags.sf != this->flags.of;
    }
    void push_handle(std::uint32_t hdl) { this->push(0x19328cu, hdl); }
    void push_buf_addr() {
        this->gp[eax] = this->gp[Register::ebp] + 0xfffffe1cu;
        this->push(0x193297u, this->gp[eax]);
    }
    void push_slot_and_save(std::uint32_t slot) {
        this->push(0x193298u, slot);
        this->call(0x19329bu, 0x1932a0u, 0x192ac1u, save_child);
    }
    void leave_frame() {
        this->gp[esp] = this->gp[Register::ebp];
        this->gp[Register::ebp] = this->pop(0x1932a0u);
        this->ret(0x1932a1u, 8u);
        this->publish(0x1932a1u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::campaign_completion_record_difficulty::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class LoadChild, class SaveChild>
bool bridge(State &s, Reference reference, LoadChild load_child, SaveChild save_child) {
    return run_owner(s, 0x193257u, 0x1932a1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, LoadChild, SaveChild>(v, c, t, load_child, save_child);
        });
}
} // namespace halo2::native_campaign_completion_record_difficulty_detail
