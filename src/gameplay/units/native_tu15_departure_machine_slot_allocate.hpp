#pragma once
// Boundary adapter for departure machine slot allocator, 19DBF0
// (native_tu15_departure_machine_slot_allocate_systems.hpp).
// ABI: EDX = departure_table*, EDI = machine_id_ptr -> EAX = slot index or -1, RET 0.
// HALO2_REFERENCE_DEPARTURE_MACHINE_SLOT_ALLOCATE=1 restores the translated body.
// HALO2_VERIFY_DEPARTURE_MACHINE_SLOT_ALLOCATE=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/units/native_tu15_departure_machine_slot_allocate_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_departure_machine_slot_allocate_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_departure_machine_slot_allocate;
using Access = logic::departure_machine_slot_allocate::Access;
using Outcome = logic::departure_machine_slot_allocate::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_DEPARTURE_MACHINE_SLOT_ALLOCATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_DEPARTURE_MACHINE_SLOT_ALLOCATE"); return v; }
enum Branch : unsigned {
    table_full,
    allocated_slot,
    branch_count,
};
static_assert(unsigned(Outcome::allocated_slot) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Departure machine slot allocate"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x19dc00u, 0x19dc2au, 0x19dc2cu, 0x19dc2fu, 0x19dc33u,
    0x19dc36u, 0x19dc3du, 0x19dc3fu, 0x19dc41u, 0x19dc45u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::dst_id_hi_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t edi_val() const { return this->gp[edi]; }

    std::uint32_t prologue_and_init_scan(std::uint32_t used_start_off) {
        this->push(0x19dbf0u, this->gp[ebx]);
        this->push(0x19dbf1u, this->gp[esi]);
        this->gp[esi] = this->flags.logic(this->gp[esi] | 0xffffffffu, 4);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = this->gp[edx] + used_start_off;
        return this->gp[ecx];
    }
    bool is_zero8(std::uint8_t v) {
        this->flags.minus(v, 0u, 1);
        return this->flags.zf;
    }
    bool advance_scan(std::uint32_t &slot, std::uint32_t &used_ptr, std::uint32_t stride, std::uint32_t max_slots) {
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        slot = this->gp[eax];
        this->gp[ecx] = this->flags.plus(this->gp[ecx], stride, 4);
        used_ptr = this->gp[ecx];
        this->flags.minus(this->gp[eax], max_slots, 4);
        return this->flags.cf;
    }
    bool is_invalid_slot(std::uint32_t slot, std::uint32_t invalid) {
        this->flags.minus(slot, invalid, 4);
        return this->flags.zf;
    }
    std::uint32_t prepare_slot_zero(std::uint32_t slot, std::uint32_t stride, std::uint32_t table_off) {
        this->gp[ecx] = slot;
        this->gp[ecx] = this->flags.product(this->gp[ecx], stride);
        this->gp[esi] = this->gp[ecx] + this->gp[edx];
        this->gp[ecx] = this->gp[esi] + table_off;
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->gp[ebx] = this->gp[ecx];
        return this->gp[ebx];
    }
    void finish_full() {
        this->gp[eax] = this->gp[esi];
        this->gp[esi] = this->pop(0x19dc10u);
        this->gp[ebx] = this->pop(0x19dc11u);
        this->ret(0x19dc12u, 0u);
        this->publish(0x19dc12u);
    }
    void finish_allocated() {
        this->gp[esi] = this->pop(0x19dc49u);
        this->gp[ebx] = this->pop(0x19dc4au);
        this->ret(0x19dc4bu, 0u);
        this->publish(0x19dc4bu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case src_id_lo_read: this->gp[edx] = v; break;
        case src_id_hi_read: this->gp[edx] = (this->gp[edx] & ~0xffffu) | (v & 0xffffu); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::departure_machine_slot_allocate::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x19dbf0u, 0x19dc4bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_departure_machine_slot_allocate_detail
