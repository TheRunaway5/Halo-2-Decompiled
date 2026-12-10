#pragma once
// Boundary adapter for network subsystem tables initializer, 69220
// (native_tu15_network_subsystem_tables_initialize_systems.hpp).
// ABI: void () -> RET 0.
// HALO2_REFERENCE_NETWORK_SUBSYSTEM_TABLES_INITIALIZE=1 restores the translated body.
// HALO2_VERIFY_NETWORK_SUBSYSTEM_TABLES_INITIALIZE=1 records the native run and replays
// the unmodified translated body against it.
#include "platform/native_tu15_network_subsystem_tables_initialize_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_network_subsystem_tables_initialize_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_network_subsystem_tables_initialize;
using Access = logic::network_subsystem_tables_initialize::Access;
using Outcome = logic::network_subsystem_tables_initialize::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_NETWORK_SUBSYSTEM_TABLES_INITIALIZE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_NETWORK_SUBSYSTEM_TABLES_INITIALIZE"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Network subsystem tables initialize"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x69229u, // table_ptr_write
    0x69233u, // primary_buf_ptr_write
    0x6923du, // secondary_buf_ptr_write
    0x69247u, // bank0_count_init_write
    0x69259u, // bank1_count_init_write
    0x69270u, // table_ptr_before_call_read
    0x6927eu, // table_ptr_after_call_read
    0x69283u, // local_primary_count_read
    0x69287u, // local_secondary_count_read
    0x6928bu, // bank0_count_final_write
    0x6928du, // bank1_count_final_write
    0x69293u, // initialized_flag_write
};

template<class State, class VtablePopulate> struct Adapter : Port<State> {
    VtablePopulate &vtable_populate;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, VtablePopulate &vp)
        : Port<State>(s, c, t, {}), vtable_populate(vp) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void prologue_and_init_constants() {
        this->gp[esp] = this->flags.minus(this->gp[esp], 8u, 4);
        this->push(0x69223u, this->gp[edi]);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[edx] = this->flags.logic(this->gp[edx] | 0xffffffffu, 4);
    }

    void rep_stosd(std::uint32_t site, std::uint32_t start, std::uint32_t count) {
        this->gp[ecx] = count;
        this->gp[edi] = start;
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xfffffffcu : 4u;
        while (this->gp[ecx] != 0u) {
            this->store(site, this->gp[edi], 4, this->gp[eax]);
            this->gp[edi] += delta;
            --this->gp[ecx];
        }
    }

    void zero_bank0(std::uint32_t start, std::uint32_t count) { rep_stosd(0x69257u, start, count); }
    void zero_bank1(std::uint32_t start, std::uint32_t count) { rep_stosd(0x69269u, start, count); }

    void push_local_primary_count_ptr() {
        this->gp[eax] = this->gp[esp] + 4u;
        this->push(0x6926fu, this->gp[eax]);
    }

    void prepare_secondary_count_ptr_and_call_populate() {
        this->gp[ecx] = this->gp[esp] + 0xcu;
        this->call(0x69279u, 0x6927eu, 0x85e70u, vtable_populate);
    }

    std::uint32_t current_esp() const { return this->gp[esp]; }

    void finish() {
        this->gp[edi] = this->pop(0x6929au);
        this->gp[esp] = this->flags.plus(this->gp[esp], 8u, 4);
        this->ret(0x6929eu, 0u);
        this->publish(0x6929eu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == table_ptr_before_call_read || a == table_ptr_after_call_read) this->gp[eax] = value;
        else if (a == local_primary_count_read) this->gp[ecx] = value;
        else if (a == local_secondary_count_read) this->gp[edx] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::network_subsystem_tables_initialize::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class VtablePopulate>
bool bridge(State &s, Reference reference, VtablePopulate vtable_populate) {
    return run_owner(s, 0x69220u, 0x6929eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, VtablePopulate>(v, c, t, vtable_populate); });
}
} // namespace halo2::native_network_subsystem_tables_initialize_detail
