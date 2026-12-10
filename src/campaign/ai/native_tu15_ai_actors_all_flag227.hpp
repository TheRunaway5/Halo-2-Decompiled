#pragma once
// Boundary adapter for AI actors all-flag227 check, 20B500
// (native_tu15_ai_actors_all_flag227_systems.hpp).
// ABI: ECX = squad_handle (or -1 for global list) -> AL = result (RET 0).
// HALO2_REFERENCE_AI_ACTORS_ALL_FLAG227=1 restores the translated body.
// HALO2_VERIFY_AI_ACTORS_ALL_FLAG227=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_ai_actors_all_flag227_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ai_actors_all_flag227_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ai_actors_all_flag227;
using Access = logic::ai_actors_all_flag227::Access;
using Outcome = logic::ai_actors_all_flag227::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_ACTORS_ALL_FLAG227"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_ACTORS_ALL_FLAG227"); return v; }
enum Branch : unsigned {
    ai_disabled,
    global_list_all_set,
    squad_list_all_set,
    short_circuit_zero,
    empty_list,
    branch_count,
};
static_assert(unsigned(Outcome::empty_list) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI actors all flag227"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x20b505u, // ai_globals_read
    0x20b50bu, // ai_enabled_read
    0x20b519u, // global_first_actor_read
    0x20b51eu, // squads_table_read
    0x20b524u, // squads_data_read
    0x20b533u, // squad_first_actor_read
    0x20b539u, // local_head_uninit_read
    0x20b53du, // actors_table_read
    0x20b54eu, // actors_data_read
    0x20b55fu, // actor_flag_read
    0x20b565u, // actor_next_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::actor_next_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t squad_handle() const { return this->gp[ecx]; }

    void prologue() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x20b503u, this->gp[ebx]);
        this->push(0x20b504u, this->gp[esi]);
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

    std::uint32_t resolve_actor_ptr(std::uint32_t actor_datum, std::uint32_t actors_data) {
        std::uint32_t idx = this->flags.logic(actor_datum & logic::datum_index_mask, 4);
        idx = this->flags.product(idx, logic::actor_stride);
        this->gp[ecx] = this->flags.plus(idx, actors_data, 4);
        return this->gp[ecx];
    }

    bool and_result_flag(std::uint8_t flag_val) {
        const std::uint32_t al = this->gp[eax] & 0xffu;
        const std::uint32_t next = this->flags.logic(al & flag_val, 1);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (next & 0xffu);
        return !this->flags.zf;
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == ai_globals_read || a == actors_table_read) this->gp[esi] = value;
        else if (a == ai_enabled_read) this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (value & 0xffu);
        else if (a == global_first_actor_read || a == squads_table_read || a == squads_data_read
            || a == squad_first_actor_read || a == local_head_uninit_read || a == actors_data_read
            || a == actor_next_read)
            this->gp[edx] = value;
    }

    void finish() {
        this->gp[esi] = this->pop(0x20b56au);
        this->gp[ebx] = this->pop(0x20b56bu);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x20b56fu, 0u);
        this->publish(0x20b56fu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ai_actors_all_flag227::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x20b500u, 0x20b56fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ai_actors_all_flag227_detail
