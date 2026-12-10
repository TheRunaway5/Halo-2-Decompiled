#pragma once
// Boundary adapter for Havok conveyor contact constraint memory requirements, 325E90
// (native_tu15_havok_conveyor_mem_requirements_base_systems.hpp).
// ABI: ECX = constraint_data_ptr, [ESP+4] = out_info_ptr -> RET 4.
// HALO2_REFERENCE_HAVOK_CONVEYOR_MEM_REQUIREMENTS_BASE=1 restores the translated body.
// HALO2_VERIFY_HAVOK_CONVEYOR_MEM_REQUIREMENTS_BASE=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/world/native_tu15_havok_conveyor_mem_requirements_base_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_havok_conveyor_mem_requirements_base_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_conveyor_mem_requirements_base;
using Access = logic::havok_conveyor_mem_requirements_base::Access;
using Outcome = logic::havok_conveyor_mem_requirements_base::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_CONVEYOR_MEM_REQUIREMENTS_BASE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_CONVEYOR_MEM_REQUIREMENTS_BASE"); return v; }
enum Branch : unsigned { below_two_contacts, two_or_more_contacts, branch_count };
static_assert(unsigned(Outcome::two_or_more_contacts) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok conveyor mem requirements base"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x325e90u, // arg_out_ptr_read
    0x325e96u, // init_jacobian_write
    0x325e98u, // init_solver_write
    0x325e9bu, // init_schema_write
    0x325e9eu, // init_runtime_write
    0x325ea5u, // contact_count_read
    0x325eb8u, // jacobian_write
    0x325eceu, // solver_write
    0x325ed1u, // runtime_write
    0x325ed4u, // schema_write
    0x325ee0u, // extra_solver_write
    0x325ee3u, // extra_runtime_write
    0x325ee6u, // extra_schema_write
};

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t self_ptr() const { return this->gp[ecx]; }

    void zero_edx() {
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
    }

    std::uint32_t compute_jacobian_and_push_esi(std::uint32_t count) {
        this->gp[edx] = count + count * 2u;
        this->gp[edx] = this->flags.shift(this->gp[edx], logic::row_shift, 4);
        this->gp[edx] = this->flags.plus(this->gp[edx], logic::jacobian_base_bytes, 4);
        this->push(0x325eb7u, this->gp[esi]);
        return this->gp[edx];
    }

    bool compute_base_rows(std::uint32_t count, std::uint32_t &solver, std::uint32_t &runtime, std::uint32_t &schema) {
        this->gp[edx] = count + 2u;
        this->gp[esi] = this->gp[edx] + this->gp[edx] * 2u;
        this->push(0x325ec0u, this->gp[edi]);
        this->gp[esi] = this->flags.shift(this->gp[esi], logic::row_shift, 4);
        this->flags.minus(count, logic::extra_row_threshold, 4);
        this->gp[edi] = logic::runtime_base_bytes + count * 4u;
        solver = this->gp[esi];
        runtime = this->gp[edi];
        schema = this->gp[edx];
        return this->flags.sf == this->flags.of;
    }

    void add_extra_row(std::uint32_t &solver, std::uint32_t &runtime, std::uint32_t &schema) {
        this->gp[esi] = this->flags.plus(this->gp[esi], logic::extra_solver_bytes, 4);
        this->gp[edi] = this->flags.plus(this->gp[edi], logic::extra_runtime_bytes, 4);
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, false);
        solver = this->gp[esi];
        runtime = this->gp[edi];
        schema = this->gp[edx];
    }

    void finish() {
        this->gp[edi] = this->pop(0x325ee9u);
        this->gp[esi] = this->pop(0x325eeau);
        this->ret(0x325eebu, logic::ret_pop_bytes);
        this->publish(0x325eebu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arg_out_ptr_read) this->gp[eax] = value;
        else if (a == contact_count_read) this->gp[ecx] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::havok_conveyor_mem_requirements_base::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x325e90u, 0x325eebu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_havok_conveyor_mem_requirements_base_detail
