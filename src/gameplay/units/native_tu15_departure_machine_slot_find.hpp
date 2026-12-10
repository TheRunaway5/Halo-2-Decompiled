#pragma once
// Boundary adapter for departure machine slot lookup, 19DC50
// (native_tu15_departure_machine_slot_find_systems.hpp).
// ABI: EDX = departure_table*, stdcall [esp+4] = machine_id_ptr -> EAX = slot or -1, RET 4.
// HALO2_REFERENCE_DEPARTURE_MACHINE_SLOT_FIND=1 restores the translated body.
// HALO2_VERIFY_DEPARTURE_MACHINE_SLOT_FIND=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/units/native_tu15_departure_machine_slot_find_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_departure_machine_slot_find_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_departure_machine_slot_find;
using Access = logic::departure_machine_slot_find::Access;
using Outcome = logic::departure_machine_slot_find::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_DEPARTURE_MACHINE_SLOT_FIND"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_DEPARTURE_MACHINE_SLOT_FIND"); return v; }
enum Branch : unsigned {
    not_found,
    found_slot,
    found_last_slot,
    branch_count,
};
static_assert(unsigned(Outcome::found_last_slot) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Departure machine slot find"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x19dc65u, 0x19dc6cu, 0x19dc79u, 0x19dc79u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::cmp_arg_word_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }
    std::uint32_t esi_val() const { return this->gp[esi]; }
    std::uint32_t edi_val() const { return this->gp[edi]; }
    std::uint32_t step2() const { return (this->s.other_flags & 0x400u) ? 0xfffffffeu : 2u; }

    std::uint32_t prologue_and_init_table(std::uint32_t table_off) {
        this->push(0x19dc50u, this->gp[ebx]);
        this->push(0x19dc51u, this->gp[ebp]);
        this->push(0x19dc52u, this->gp[esi]);
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->push(0x19dc58u, this->gp[edi]);
        this->gp[edx] = this->flags.plus(this->gp[edx], table_off, 4);
        return this->gp[edx];
    }
    bool is_still_searching(std::uint32_t invalid) {
        this->flags.minus(this->gp[eax], invalid, 4);
        return this->flags.zf;
    }
    bool is_nonzero8(std::uint8_t v) {
        this->flags.logic(v & v, 1);
        return !this->flags.zf;
    }
    void prepare_word_compare(std::uint32_t slot_ptr, std::uint32_t arg_ptr, std::uint32_t words) {
        this->gp[edi] = arg_ptr;
        this->gp[ecx] = words;
        this->gp[esi] = slot_ptr;
        this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebp], 4);
    }
    bool step_word_compare(std::uint16_t lhs, std::uint16_t rhs) {
        this->flags.minus(lhs, rhs, 2);
        const std::uint32_t d = step2();
        this->gp[esi] += d;
        this->gp[edi] += d;
        --this->gp[ecx];
        return this->flags.zf;
    }
    bool last_compare_equal() const { return this->flags.zf; }
    std::uint32_t record_match() {
        this->gp[eax] = this->gp[ebx];
        return this->gp[eax];
    }
    bool advance_slot(std::uint32_t &slot_ptr, std::uint32_t stride, std::uint32_t max_slots) {
        this->gp[ebx] = this->flags.increment(this->gp[ebx], 4, false);
        this->gp[edx] = this->flags.plus(this->gp[edx], stride, 4);
        slot_ptr = this->gp[edx];
        this->flags.minus(this->gp[ebx], max_slots, 4);
        return this->flags.cf;
    }
    void finish(std::uint32_t pop_bytes) {
        this->gp[edi] = this->pop(0x19dc89u);
        this->gp[esi] = this->pop(0x19dc8au);
        this->gp[ebp] = this->pop(0x19dc8bu);
        this->gp[ebx] = this->pop(0x19dc8cu);
        this->ret(0x19dc8du, pop_bytes);
        this->publish(0x19dc8du);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case slot_used_read: this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case arg_id_ptr_read: this->gp[edi] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::departure_machine_slot_find::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x19dc50u, 0x19dc8du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_departure_machine_slot_find_detail
