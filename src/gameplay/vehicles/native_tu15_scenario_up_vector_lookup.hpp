#pragma once
// Boundary adapter for scenario up-vector lookup, 1AA2B0
// (native_tu15_scenario_up_vector_lookup_systems.hpp).
// ABI: EAX = out_vec3_ptr, ECX = int32 index -> void (RET 0).
// HALO2_REFERENCE_SCENARIO_UP_VECTOR_LOOKUP=1 restores the translated body.
// HALO2_VERIFY_SCENARIO_UP_VECTOR_LOOKUP=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/vehicles/native_tu15_scenario_up_vector_lookup_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_scenario_up_vector_lookup_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_scenario_up_vector_lookup;
using Access = logic::scenario_up_vector_lookup::Access;
using Outcome = logic::scenario_up_vector_lookup::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SCENARIO_UP_VECTOR_LOOKUP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SCENARIO_UP_VECTOR_LOOKUP"); return v; }
enum Branch : unsigned { no_active_bsp, negative_index, index_oob, resolved_vec3, branch_count };
static_assert(unsigned(Outcome::resolved_vec3) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Scenario up vector lookup"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1aa2b1u, // active_bsp_ptr_read
    0x1aa2bbu, // default_vec3_ptr_read
    0x1aa2c1u, // default_x_read
    0x1aa2c3u, // default_y_read
    0x1aa2c6u, // default_z_read
    0x1aa2cdu, // bsp_globals_ptr_read
    0x1aa2d5u, // vector_count_read
    0x1aa2ddu, // vector_array_ptr_read
    0x1aa2e9u, // sample_x_read
    0x1aa2ebu, // sample_y_read
    0x1aa2eeu, // sample_z_read
    0x1aa2f3u, // out_x_write
    0x1aa2f5u, // out_y_write
    0x1aa2f8u, // out_z_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_z_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t index_reg() const { return this->gp[ecx]; }

    void push_ebx() { this->push(0x1aa2b0u, this->gp[ebx]); }

    bool test_nonzero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    void push_esi_edi() {
        this->push(0x1aa2b9u, this->gp[esi]);
        this->push(0x1aa2bau, this->gp[edi]);
    }

    bool test_index_negative(std::uint32_t idx) {
        this->flags.logic(idx & idx, 4);
        return this->flags.sf != this->flags.of;
    }

    bool is_index_in_bounds(std::uint32_t idx, std::uint32_t count) {
        this->flags.minus(idx, count, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t compute_elem_ptr(std::uint32_t arr, std::uint32_t idx) {
        const std::uint32_t idx_x3 = idx + idx * 2u;
        const std::uint32_t elem = arr + idx_x3 * 4u;
        this->gp[ecx] = elem;
        return elem;
    }

    std::uint32_t set_out_ptr() {
        this->gp[ecx] = this->gp[eax];
        return this->gp[ecx];
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == active_bsp_ptr_read || a == bsp_globals_ptr_read) this->gp[ebx] = value;
        else if (a == default_vec3_ptr_read || a == default_z_read || a == sample_z_read) this->gp[edi] = value;
        else if (a == default_x_read || a == vector_array_ptr_read || a == sample_x_read) this->gp[edx] = value;
        else if (a == default_y_read || a == sample_y_read) this->gp[esi] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->gp[edi] = this->pop(0x1aa2fbu);
        this->gp[esi] = this->pop(0x1aa2fcu);
        this->gp[ebx] = this->pop(0x1aa2fdu);
        this->ret(0x1aa2feu, 0u);
        this->publish(0x1aa2feu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::scenario_up_vector_lookup::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1aa2b0u, 0x1aa2feu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_scenario_up_vector_lookup_detail
