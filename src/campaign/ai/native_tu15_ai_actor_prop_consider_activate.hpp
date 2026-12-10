#pragma once
// Boundary adapter for AI actor prop consider activate, 265620
// (native_tu15_ai_actor_prop_consider_activate_systems.hpp).
// ABI: void (EAX = actor_handle, ECX = prop_ref_handle) -> RET 0.
// HALO2_REFERENCE_AI_ACTOR_PROP_CONSIDER_ACTIVATE=1 restores the translated body.
// HALO2_VERIFY_AI_ACTOR_PROP_CONSIDER_ACTIVATE=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_ai_actor_prop_consider_activate_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_actor_prop_consider_activate_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ai_actor_prop_consider_activate;
using Access = logic::ai_actor_prop_consider_activate::Access;
using Outcome = logic::ai_actor_prop_consider_activate::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_ACTOR_PROP_CONSIDER_ACTIVATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_ACTOR_PROP_CONSIDER_ACTIVATE"); return v; }
enum Branch : unsigned {
    ref_mismatch,
    deactivate_no_unit,
    deactivate_with_vocalize,
    force_activate,
    roll_activate_one,
    roll_activate_zero,
    branch_count,
};
static_assert(unsigned(Outcome::roll_activate_zero) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI actor prop consider activate"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x265620u, // actors_table_read
    0x265627u, // prop_refs_table_read
    0x26562du, // prop_refs_data_read
    0x265631u, // actors_data_read
    0x26564bu, // prop_ref_target_read
    0x26564fu, // actor_active_ref_read
    0x265660u, // actor_deactivate_flag_read
    0x26566au, // actor_prop_active_clear
    0x265671u, // actors_data_reload_read
    0x265674u, // actor_unit_handle_read
    0x265693u, // actor_substate_read
    0x26569du, // actor_prop_kind_read
    0x2656b0u, // actor_char_def_read
    0x2656b8u, // random_seed_ptr_read
    0x2656c5u, // char_def_threshold_read
    0x2656d4u, // actor_prop_active_roll_one
    0x2656e0u, // actor_prop_active_roll_zero
    0x2656e9u, // actor_prop_active_force_one
};

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void save_ebx() { this->push(0x265626u, this->gp[ebx]); }
    void save_esi() { this->push(0x265630u, this->gp[esi]); }
    std::uint32_t actor_ptr() const { return this->gp[esi]; }

    struct Offsets {
        std::uint32_t actor_offset;
        std::uint32_t prop_ref_offset;
    };

    Offsets compute_offsets(std::uint32_t mask, std::uint32_t actor_stride, std::uint32_t ref_stride) {
        this->push(0x265634u, this->gp[edi]);
        this->gp[eax] = this->flags.logic(this->gp[eax] & mask, 4);
        this->gp[edi] = this->gp[ecx];
        this->gp[eax] = this->flags.product(this->gp[eax], actor_stride);
        this->gp[edi] = this->flags.logic(this->gp[edi] & mask, 4);
        this->gp[edi] = this->flags.product(this->gp[edi], ref_stride);
        return {this->gp[eax], this->gp[edi]};
    }

    std::uint32_t add_actor_base(std::uint32_t actors_data, std::uint32_t actor_offset) {
        this->gp[esi] = this->flags.plus(actors_data, actor_offset, 4);
        return this->gp[esi];
    }

    bool compare_prop_ref_match(std::uint32_t active_ref) {
        this->flags.minus(this->gp[ecx], active_ref, 4);
        return this->flags.zf;
    }

    bool test_byte_nonzero(std::uint32_t val) {
        const std::uint8_t b = static_cast<std::uint8_t>(val & 0xffu);
        this->flags.logic(b & b, 1);
        return !this->flags.zf;
    }

    bool compare_invalid(std::uint32_t val, std::uint32_t invalid_val) {
        this->flags.minus(val, invalid_val, 4);
        return this->flags.zf;
    }

    void call_vocalize_and_finish(std::uint32_t unit_handle, std::uint32_t event_id, std::uint32_t target) {
        this->push(0x26567du, 0u);
        this->push(0x26567fu, 0xffffffffu);
        this->push(0x265681u, 0xffffffffu);
        this->push(0x265683u, this->gp[edi]);
        this->push(0x265684u, unit_handle);
        this->push(0x265685u, event_id);
        this->call_routed(route, 0x26568au, 0x26568fu, target);
        this->gp[edi] = this->pop(0x26568fu);
        this->gp[esi] = this->pop(0x265690u);
        this->gp[ebx] = this->pop(0x265691u);
        this->ret(0x265692u, 0u);
        this->publish(0x265692u);
    }

    bool compare_word_equal(std::uint32_t val, std::uint32_t expected) {
        this->flags.minus(val & 0xffffu, expected, 2);
        return this->flags.zf;
    }

    void call_char_def_lookup(std::uint32_t target) {
        this->call_routed(route, 0x2656b3u, 0x2656b8u, target);
    }

    std::uint32_t save_char_def_and_call_random(std::uint32_t target) {
        this->gp[edi] = this->gp[eax];
        this->call_routed(route, 0x2656c0u, 0x2656c5u, target);
        return this->gp[edi];
    }

    bool compare_roll_strictly_greater(std::uint32_t threshold_bits) {
        this->s.fp.push(static_cast<long double>(std::bit_cast<float>(threshold_bits)));
        this->s.fp.status &= ~0x200u;
        this->s.flags = this->flags;
        this->s.compare_and_pop(this->s.fp.st(1));
        this->flags = this->s.flags;
        this->s.fp.st(0) = this->s.fp.st(0);
        this->s.fp.status &= ~0x200u;
        this->s.fp.pop();
        return !this->flags.cf && !this->flags.zf;
    }

    void prepare_roll_one_and_pop_edi() {
        this->gp[eax] = 1u;
        this->gp[edi] = this->pop(0x2656d3u);
    }

    void finish_after_roll_one() {
        this->gp[esi] = this->pop(0x2656dau);
        this->gp[ebx] = this->pop(0x2656dbu);
        this->ret(0x2656dcu, 0u);
        this->publish(0x2656dcu);
    }

    void prepare_roll_zero_and_pop_edi() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[edi] = this->pop(0x2656dfu);
    }

    void finish_after_roll_zero() {
        this->gp[esi] = this->pop(0x2656e6u);
        this->gp[ebx] = this->pop(0x2656e7u);
        this->ret(0x2656e8u, 0u);
        this->publish(0x2656e8u);
    }

    void finish_common() {
        this->gp[edi] = this->pop(0x2656f0u);
        this->gp[esi] = this->pop(0x2656f1u);
        this->gp[ebx] = this->pop(0x2656f2u);
        this->ret(0x2656f3u, 0u);
        this->publish(0x2656f3u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == actors_table_read) this->gp[edx] = value;
        else if (a == prop_refs_table_read || a == prop_refs_data_read || a == actor_active_ref_read) this->gp[ebx] = value;
        else if (a == actors_data_read) this->gp[esi] = value;
        else if (a == prop_ref_target_read) this->gp[edi] = value;
        else if (a == actor_deactivate_flag_read) this->gp[ecx] = (this->gp[ecx] & 0xffffff00u) | (value & 0xffu);
        else if (a == actors_data_reload_read || a == actor_char_def_read || a == random_seed_ptr_read) this->gp[ecx] = value;
        else if (a == actor_unit_handle_read) this->gp[eax] = value;
        else if (a == actor_prop_kind_read) this->gp[eax] = (this->gp[eax] & 0xffff0000u) | (value & 0xffffu);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ai_actor_prop_consider_activate::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x265620u, 0x2656f3u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ai_actor_prop_consider_activate_detail
