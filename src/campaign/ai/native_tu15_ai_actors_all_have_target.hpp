#pragma once
// Boundary adapter for AI actors all-have-target check, 20B570
// (native_tu15_ai_actors_all_have_target_systems.hpp).
// ABI: ECX = squad_handle (or -1 for global list) -> AL = result (RET 0).
// HALO2_REFERENCE_AI_ACTORS_ALL_HAVE_TARGET=1 restores the translated body.
// HALO2_VERIFY_AI_ACTORS_ALL_HAVE_TARGET=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_ai_actors_all_have_target_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ai_actors_all_have_target_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ai_actors_all_have_target;
using Access = logic::ai_actors_all_have_target::Access;
using Outcome = logic::ai_actors_all_have_target::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_ACTORS_ALL_HAVE_TARGET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_ACTORS_ALL_HAVE_TARGET"); return v; }
enum Branch : unsigned {
    ai_disabled,
    global_list_all_targeted,
    squad_list_all_targeted,
    short_circuit_no_target,
    empty_list,
    branch_count,
};
static_assert(unsigned(Outcome::empty_list) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI actors all have target"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x20b576u, // ai_globals_read
    0x20b57cu, // ai_enabled_read
    0x20b58au, // global_first_actor_read
    0x20b58fu, // squads_table_read
    0x20b595u, // squads_data_read
    0x20b5a4u, // squad_first_actor_read
    0x20b5aau, // local_head_uninit_read
    0x20b5aeu, // actors_table_read
    0x20b5bfu, // actors_data_read
    0x20b5ceu, // actor_target_read
    0x20b5d7u, // actor_next_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::actor_next_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t squad_handle() const { return this->gp[ecx]; }

    void prologue() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x20b573u, this->gp[ebx]);
        this->push(0x20b574u, this->gp[ebp]);
        this->push(0x20b575u, this->gp[esi]);
    }

    bool test_enabled_and_init_result(std::uint8_t enabled) {
        this->flags.logic(enabled & enabled, 1);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u;
        return !this->flags.zf;
    }

    bool is_invalid_datum(std::uint32_t datum) {
        this->flags.minus(datum, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    std::uint32_t compute_squad_offset(std::uint32_t squad_handle) {
        std::uint32_t idx = this->flags.logic(squad_handle & logic::datum_index_mask, 4);
        idx = this->flags.product(idx, logic::squad_stride);
        this->gp[ecx] = idx;
        return idx;
    }

    bool is_enabled_byte(std::uint8_t enabled) {
        this->flags.logic(enabled & enabled, 1);
        return !this->flags.zf;
    }

    std::uint32_t copy_actor_datum(std::uint32_t cur_actor) {
        this->gp[ecx] = cur_actor;
        return cur_actor;
    }

    std::uint32_t compute_actor_offset(std::uint32_t actor_datum) {
        std::uint32_t idx = this->flags.logic(actor_datum & logic::datum_index_mask, 4);
        idx = this->flags.product(idx, logic::actor_stride);
        this->gp[ecx] = idx;
        return idx;
    }

    std::uint32_t add_actors_data(std::uint32_t actor_off, std::uint32_t actors_data) {
        this->gp[ecx] = this->flags.plus(actor_off, actors_data, 4);
        return this->gp[ecx];
    }

    bool and_target_valid(std::uint32_t target) {
        this->flags.minus(target, logic::invalid_datum, 4);
        const std::uint32_t valid = this->flags.zf ? 0u : 1u;
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | valid;
        const std::uint32_t al = this->gp[eax] & 0xffu;
        const std::uint32_t next = this->flags.logic(al & valid, 1);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (next & 0xffu);
        return !this->flags.zf;
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == ai_globals_read || a == actors_table_read) this->gp[esi] = value;
        else if (a == ai_enabled_read) this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (value & 0xffu);
        else if (a == actor_target_read) this->gp[ebp] = value;
        else if (a == global_first_actor_read || a == squads_table_read || a == squads_data_read
            || a == squad_first_actor_read || a == local_head_uninit_read || a == actors_data_read
            || a == actor_next_read)
            this->gp[edx] = value;
    }

    void finish() {
        this->gp[esi] = this->pop(0x20b5e4u);
        this->gp[ebp] = this->pop(0x20b5e5u);
        this->gp[ebx] = this->pop(0x20b5e6u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x20b5eau, 0u);
        this->publish(0x20b5eau);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ai_actors_all_have_target::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x20b570u, 0x20b5eau, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ai_actors_all_have_target_detail
