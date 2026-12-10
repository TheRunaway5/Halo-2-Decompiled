#pragma once
// Boundary adapter for unit recorded-animation predicate, 2039B0
// (native_tu15_unit_has_recorded_animation_systems.hpp).
// ABI: [ESP+4] = unit_datum -> AL = 1 if active animation found, else 0 (RET 4).
// HALO2_REFERENCE_UNIT_HAS_RECORDED_ANIMATION=1 restores the translated body.
// HALO2_VERIFY_UNIT_HAS_RECORDED_ANIMATION=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "campaign/scripting/native_tu15_unit_has_recorded_animation_systems.hpp"

namespace halo2::native_unit_has_recorded_animation_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_unit_has_recorded_animation;
using Access = logic::unit_has_recorded_animation::Access;
using Outcome = logic::unit_has_recorded_animation::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_HAS_RECORDED_ANIMATION"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_HAS_RECORDED_ANIMATION"); return v; }
enum Branch : unsigned {
    empty_or_limit_reached,
    bitset_exhausted,
    null_slot_abort,
    matched_active_unit,
    branch_count
};
static_assert(unsigned(Outcome::matched_active_unit) == Branch::matched_active_unit);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit has recorded animation"}; return v; }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::header_ptr_read: return 0x2039b3u;
        case Access::outer_limit_read: return 0x2039c3u;
        case Access::in_use_bits_ptr_read: return 0x2039c8u;
        case Access::bitset_word_read: return 0x2039e1u;
        case Access::inner_limit_read: return 0x2039e6u;
        case Access::element_stride_read: return 0x2039f9u;
        case Access::data_base_read: return 0x2039fcu;
        case Access::target_unit_arg_read: return 0x203a06u;
        case Access::slot_unit_datum_read: return 0x203a0au;
        case Access::slot_flags_read: return 0x203a0fu;
        }
        return 0x2039b0u;
    }

    void prologue_save() {
        this->push(0x2039b0u, this->gp[ebp]);
        this->push(0x2039b1u, this->gp[esi]);
        this->push(0x2039b2u, this->gp[edi]);
    }

    void init_search() {
        const std::uint32_t al = this->flags.logic((this->gp[eax] & 0xffu) ^ (this->gp[eax] & 0xffu), 1);
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | (al & 0xffu);
        this->gp[edx] = this->flags.logic(this->gp[edx] | logic::invalid_index, 4);
    }

    bool inc_index_non_negative() {
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, false);
        return !this->flags.sf;
    }

    bool index_below_limit(std::uint32_t limit) {
        this->flags.minus(this->gp[edx], limit, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t compute_bit_mask_and_word_idx() {
        this->gp[ecx] = this->flags.logic(this->gp[edx] & 0x1fu, 4);
        this->gp[ebp] = this->flags.shift(1u, this->gp[ecx] & 0xffu, 4);
        this->gp[ecx] = this->flags.right(this->gp[edx], 5u, 4, true);
        return this->gp[ecx];
    }

    bool bit_is_set(std::uint32_t word) {
        this->flags.logic(word & this->gp[ebp], 4);
        return !this->flags.zf;
    }

    bool inc_and_below_inner_limit(std::uint32_t inner_limit) {
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, false);
        this->flags.minus(this->gp[edx], inner_limit, 4);
        return this->flags.sf != this->flags.of;
    }

    bool index_is_invalid() {
        this->flags.minus(this->gp[edx], logic::invalid_index, 4);
        return this->flags.zf;
    }

    std::uint32_t compute_slot_ptr(std::uint32_t stride, std::uint32_t data_base) {
        this->gp[ecx] = this->flags.product(stride, this->gp[edx]);
        this->gp[ecx] = this->flags.plus(this->gp[ecx], data_base, 4);
        return this->gp[ecx];
    }

    bool slot_is_null() const { return this->flags.zf; }

    bool unit_matches(std::uint32_t slot_unit, std::uint32_t target_unit) {
        this->flags.minus(slot_unit, target_unit, 4);
        return this->flags.zf;
    }

    bool flag_is_clear(std::uint32_t slot_flags, std::uint32_t mask) {
        this->flags.logic((slot_flags & 0xffu) & mask, 1);
        return this->flags.zf;
    }

    void set_found_true() {
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | 1u;
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::header_ptr_read: this->gp[edi] = value; break;
        case Access::in_use_bits_ptr_read: this->gp[esi] = value; break;
        case Access::inner_limit_read: this->gp[ecx] = value; break;
        case Access::element_stride_read: this->gp[ecx] = value; break;
        case Access::data_base_read: this->gp[esi] = value; break;
        case Access::target_unit_arg_read: this->gp[esi] = value; break;
        default: break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish_bitset_exhausted(std::uint32_t cleanup_bytes) {
        this->gp[edi] = this->pop(0x2039eeu);
        this->gp[esi] = this->pop(0x2039efu);
        this->gp[ebp] = this->pop(0x2039f0u);
        this->ret(0x2039f1u, cleanup_bytes);
        this->publish(0x2039f1u);
    }

    void finish(std::uint32_t cleanup_bytes) {
        this->gp[edi] = this->pop(0x203a17u);
        this->gp[esi] = this->pop(0x203a18u);
        this->gp[ebp] = this->pop(0x203a19u);
        this->ret(0x203a1au, cleanup_bytes);
        this->publish(0x203a1au);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_has_recorded_animation::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x2039b0u, 0x203a1au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_unit_has_recorded_animation_detail
