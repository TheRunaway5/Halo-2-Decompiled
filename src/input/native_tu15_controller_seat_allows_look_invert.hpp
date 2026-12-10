#pragma once
// Boundary adapter for controller seated vehicle look-invert predicate, 21EF20
// (native_tu15_controller_seat_allows_look_invert_systems.hpp).
// ABI: EAX = controller_index -> AL = 0 or 1, RET 0.
// HALO2_REFERENCE_CONTROLLER_SEAT_ALLOWS_LOOK_INVERT=1 restores the translated body.
// HALO2_VERIFY_CONTROLLER_SEAT_ALLOWS_LOOK_INVERT=1 records the native run and replays
// the unmodified translated body against it.
#include "input/native_tu15_controller_seat_allows_look_invert_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_controller_seat_allows_look_invert_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_controller_seat_allows_look_invert;
using Access = logic::controller_seat_allows_look_invert::Access;
using Outcome = logic::controller_seat_allows_look_invert::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CONTROLLER_SEAT_ALLOWS_LOOK_INVERT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CONTROLLER_SEAT_ALLOWS_LOOK_INVERT"); return v; }
enum Branch : unsigned {
    no_unit,
    no_parent_or_seat,
    category_mismatch,
    seat_flag_clear,
    seat_flag_set,
    branch_count,
};
static_assert(unsigned(Outcome::seat_flag_set) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Controller seat allows look invert"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x21ef25u, 0x21ef2bu, 0x21ef39u, 0x21ef3fu, 0x21ef4du,
    0x21ef58u, 0x21ef5eu, 0x21ef6bu, 0x21ef6fu, 0x21ef77u,
    0x21ef8du, 0x21ef91u, 0x21ef93u, 0x21efa2u, 0x21efa6u,
    0x21efb9u, 0x21efc8u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::seat_flags_read) + 1u);

template<class State, bool PublishInstructions = false>
struct Adapter : Port<State, PublishInstructions> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State, PublishInstructions>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t eax_val() const { return this->gp[eax]; }

    bool is_controller_invalid(std::uint32_t inv) {
        this->at(0x21ef20u);
        this->flags.minus(this->gp[eax], inv, 4);
        this->at(0x21ef23u);
        return this->flags.zf;
    }
    bool is_player_invalid(std::uint32_t ph, std::uint32_t inv) {
        this->gp[eax] = ph;
        this->at(0x21ef2fu);
        this->flags.minus(ph, inv, 4);
        this->at(0x21ef32u);
        return this->flags.zf;
    }
    void set_ecx_invalid() {
        this->at(0x21ef34u);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | 0xffffffffu, 4);
        this->at(0x21ef37u);
    }
    std::uint32_t compute_player_off(std::uint32_t ph, std::uint32_t mask, std::uint32_t stride) {
        this->at(0x21ef42u);
        this->gp[eax] = this->flags.logic(ph & mask, 4);
        this->at(0x21ef47u);
        this->gp[eax] = this->flags.product(this->gp[eax], stride);
        return this->gp[eax];
    }
    void set_ecx_unit(std::uint32_t uh) { this->gp[ecx] = uh; }
    bool clear_al_and_is_unit_invalid(std::uint32_t inv) {
        this->at(0x21ef51u);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        const std::uint32_t z = this->flags.logic(al ^ al, 1);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (z & 0xffu);
        this->at(0x21ef53u);
        this->flags.minus(this->gp[ecx], inv, 4);
        this->at(0x21ef56u);
        return this->flags.zf;
    }
    std::uint32_t prep_unit_lookup_and_push_esi(std::uint32_t mask) {
        this->at(0x21ef61u);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & mask, 4);
        const std::uint32_t idx = this->gp[ecx];
        this->at(0x21ef67u);
        this->gp[ecx] = idx * 3u;
        this->push(0x21ef6au, this->gp[esi]);
        return idx;
    }
    bool is_parent_invalid(std::uint32_t ph, std::uint32_t inv) {
        this->gp[ecx] = ph;
        this->at(0x21ef72u);
        this->flags.minus(ph, inv, 4);
        this->at(0x21ef75u);
        return this->flags.zf;
    }
    bool is_seat_invalid(std::uint16_t s16, std::uint16_t inv16) {
        this->gp[esi] = (this->gp[esi] & ~0xffffu) | s16;
        this->at(0x21ef7eu);
        this->flags.minus(this->gp[esi] & 0xffffu, inv16, 2);
        this->at(0x21ef82u);
        return this->flags.zf;
    }
    std::uint32_t prep_parent_lookup(std::uint32_t ph, std::uint32_t mask) {
        this->at(0x21ef84u);
        this->gp[ecx] = this->flags.logic(ph & mask, 4);
        const std::uint32_t idx = this->gp[ecx];
        this->at(0x21ef8au);
        this->gp[ecx] = idx * 3u;
        return idx;
    }
    std::uint32_t compute_tag_off(std::uint32_t tag, std::uint32_t mask, std::uint32_t shift) {
        this->at(0x21ef99u);
        this->gp[ecx] = this->flags.logic(tag & mask, 4);
        this->at(0x21ef9fu);
        this->gp[ecx] = this->flags.shift(this->gp[ecx], shift, 4);
        return this->gp[ecx];
    }
    bool is_supported_category(std::uint16_t cat, std::uint16_t c1, std::uint16_t c2) {
        this->gp[edx] = (this->gp[edx] & ~0xffffu) | cat;
        this->at(0x21efadu);
        this->flags.minus(cat, c1, 2);
        this->at(0x21efb1u);
        if (this->flags.zf) return true;
        this->at(0x21efb3u);
        this->flags.minus(cat, c2, 2);
        this->at(0x21efb7u);
        return this->flags.zf;
    }
    std::uint32_t compute_seat_off(std::uint32_t stride) {
        this->at(0x21efbfu);
        this->gp[edx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(this->gp[esi] & 0xffffu))));
        this->at(0x21efc2u);
        this->gp[edx] = this->flags.product(this->gp[edx], stride);
        return this->gp[edx];
    }
    bool test_seat_flag(std::uint32_t sf, std::uint32_t shift, std::uint8_t mask) {
        this->at(0x21efcbu);
        this->gp[edx] = this->flags.right(sf, shift, 4, false);
        this->at(0x21efceu);
        this->flags.logic((this->gp[edx] & 0xffu) & mask, 1);
        this->at(0x21efd1u);
        if (this->flags.zf) return false;
        this->at(0x21efd3u);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u;
        return true;
    }
    void finish_no_esi() {
        this->ret(0x21efd6u, 0u);
        this->publish(0x21efd6u);
    }
    void finish_with_esi() {
        this->gp[esi] = this->pop(0x21efd5u);
        this->ret(0x21efd6u, 0u);
        this->publish(0x21efd6u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case player_mapping_read:
        case players_data_read:
        case parent_tag_read:
        case parent_def_read:
        case seats_ptr_read: this->gp[ecx] = v; break;
        case players_table_read:
        case object_table_read:
        case object_data_read:
        case parent_ptr_read:
        case tag_instances_read:
        case seat_flags_read: this->gp[edx] = v; break;
        case unit_ptr_read: this->gp[esi] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::controller_seat_allows_look_invert::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State>
void run_native(State &s) {
    Adapter<State, true> owner(s, nullptr, nullptr);
    owner.run();
}

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x21ef20u, 0x21efd6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_controller_seat_allows_look_invert_detail
