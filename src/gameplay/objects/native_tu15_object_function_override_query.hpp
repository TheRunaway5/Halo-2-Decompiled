#pragma once
// Boundary adapter for object function override query, 10FB70
// (native_tu15_object_function_override_query_systems.hpp).
// ABI: EBX = object_handle, [ESP+4] = func_name, [ESP+8] = out_value_ptr,
//      [ESP+0xC] = out_slot_ptr -> AL = found (RET 12).
// HALO2_REFERENCE_OBJECT_FUNCTION_OVERRIDE_QUERY=1 restores the translated body.
// HALO2_VERIFY_OBJECT_FUNCTION_OVERRIDE_QUERY=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/objects/native_tu15_object_function_override_query_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_object_function_override_query_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_function_override_query;
using Access = logic::object_function_override_query::Access;
using Outcome = logic::object_function_override_query::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBJECT_FUNCTION_OVERRIDE_QUERY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBJECT_FUNCTION_OVERRIDE_QUERY"); return v; }
enum Branch : unsigned {
    invalid_object_handle,
    not_found,
    found_interpolated,
    found_elapsed_complete,
    found_zero_duration,
    branch_count,
};
static_assert(unsigned(Outcome::found_zero_duration) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object function override query"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x10fb70u, // out_slot_ptr_init_read
    0x10fb7au, // func_name_arg_read
    0x10fb7eu, // out_slot_init_write
    0x10fb8cu, // globals_ptr_read
    0x10fba0u, // slot_handle_read
    0x10fba4u, // slot_func_name_read
    0x10fbbdu, // entry_duration_read
    0x10fbc1u, // entry_start_val_read
    0x10fbc7u, // entry_target_val_read
    0x10fbd0u, // game_time_ptr_read
    0x10fbd6u, // current_tick_read
    0x10fbd9u, // entry_start_tick_read
    0x10fbe4u, // out_value_ptr_interp_read
    0x10fc00u, // out_value_interp_write
    0x10fc04u, // out_slot_ptr_interp_read
    0x10fc0au, // out_slot_interp_write
    0x10fc12u, // out_value_ptr_clamp_read
    0x10fc16u, // out_slot_ptr_clamp_read
    0x10fc1au, // out_value_clamp_write
    0x10fc1fu, // out_slot_clamp_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_slot_clamp_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    bool begin_check_object_handle() {
        const std::uint32_t al = this->gp[eax] & 0xffu;
        const std::uint32_t zero = this->flags.logic(al ^ al, 1);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (zero & 0xffu);
        this->flags.minus(this->gp[ebx], logic::invalid_handle, 4);
        return this->flags.zf;
    }

    void push_ebp() { this->push(0x10fb79u, this->gp[ebp]); }

    void finish_invalid() {
        this->gp[ebp] = this->pop(0x10fc24u);
        this->ret(0x10fc25u, logic::ret_pop_bytes);
        this->publish(0x10fc25u);
    }

    void push_esi_edi() {
        this->push(0x10fb8au, this->gp[esi]);
        this->push(0x10fb8bu, this->gp[edi]);
    }

    void init_search(std::uint32_t globals) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[esi] = globals;
        this->gp[edx] = globals + logic::handle_table_offset;
    }

    bool handle_matches(std::uint32_t slot_handle) {
        this->flags.minus(slot_handle, this->gp[ebx], 4);
        return this->flags.zf;
    }

    bool name_matches(std::uint32_t slot_name, std::uint32_t func_name) {
        this->flags.minus(slot_name, func_name, 4);
        return this->flags.zf;
    }

    bool advance_search(std::uint32_t &slot, std::uint32_t &handle_ptr, std::uint32_t &entry_ptr) {
        slot = this->flags.increment(slot, 4, false);
        this->gp[ecx] = slot;
        handle_ptr = this->flags.plus(handle_ptr, 4u, 4);
        this->gp[edx] = handle_ptr;
        entry_ptr = this->flags.plus(entry_ptr, logic::entry_stride, 4);
        this->gp[esi] = entry_ptr;
        this->flags.minus(slot, logic::override_slot_count, 4);
        return this->flags.cf;
    }

    void finish_not_found() {
        this->gp[edi] = this->pop(0x10fbb4u);
        this->gp[esi] = this->pop(0x10fbb5u);
        this->gp[ebp] = this->pop(0x10fbb6u);
        this->ret(0x10fbb7u, logic::ret_pop_bytes);
        this->publish(0x10fbb7u);
    }

    std::uint32_t compute_match_entry(std::uint32_t globals, std::uint32_t slot) {
        const std::uint32_t idx5 = slot + slot * 4u;
        this->gp[edx] = idx5;
        return globals + idx5 * 4u;
    }

    void set_start_val(std::uint32_t bits) { this->s.xmm[1] = scalar(bits); }
    void set_target_val(std::uint32_t bits) { this->s.xmm[0] = scalar(bits); }
    std::uint32_t target_val_bits() const { return scalar_bits(this->s.xmm[0]); }
    void set_match_entry_reg(std::uint32_t match_entry) { this->gp[eax] = match_entry; }

    std::uint32_t compute_elapsed(std::uint32_t cur_tick, std::uint32_t start_tick) {
        this->gp[edx] = this->flags.minus(cur_tick, start_tick, 4);
        return this->gp[edx];
    }

    bool is_elapsed_lt_duration(std::uint32_t elapsed, std::uint32_t duration) {
        this->flags.minus(elapsed, duration, 4);
        return this->flags.sf != this->flags.of;
    }

    bool is_zero_duration(std::uint32_t duration) {
        this->flags.logic(duration & duration, 4);
        return this->flags.zf;
    }

    std::uint32_t interpolate(std::uint32_t elapsed, std::uint32_t duration) {
        this->s.xmm[3] = _mm_cvtsi32_ss(this->s.xmm[3], std::bit_cast<std::int32_t>(duration));
        this->s.xmm[2] = _mm_cvtsi32_ss(this->s.xmm[2], std::bit_cast<std::int32_t>(elapsed));
        this->s.xmm[2] = _mm_div_ss(this->s.xmm[2], this->s.xmm[3]);
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[0]);
        this->s.xmm[2] = _mm_add_ss(this->s.xmm[2], this->s.xmm[1]);
        return scalar_bits(this->s.xmm[2]);
    }

    void pop_edi_esi_for_interp() {
        this->gp[edi] = this->pop(0x10fc08u);
        this->gp[esi] = this->pop(0x10fc09u);
    }

    void finish_found_interp() {
        this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u;
        this->gp[ebp] = this->pop(0x10fc0eu);
        this->ret(0x10fc0fu, logic::ret_pop_bytes);
        this->publish(0x10fc0fu);
    }

    void pop_edi_for_clamp() {
        this->gp[edi] = this->pop(0x10fc1eu);
    }

    void finish_found_clamp() {
        this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u;
        this->gp[esi] = this->pop(0x10fc23u);
        this->gp[ebp] = this->pop(0x10fc24u);
        this->ret(0x10fc25u, logic::ret_pop_bytes);
        this->publish(0x10fc25u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == out_slot_ptr_init_read) this->gp[ecx] = value;
        else if (a == func_name_arg_read) this->gp[ebp] = value;
        else if (a == globals_ptr_read) this->gp[edi] = value;
        else if (a == entry_duration_read) this->gp[esi] = value;
        else if (a == game_time_ptr_read || a == current_tick_read || a == out_value_ptr_clamp_read) this->gp[edx] = value;
        else if (a == out_value_ptr_interp_read || a == out_slot_ptr_interp_read || a == out_slot_ptr_clamp_read) this->gp[eax] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::object_function_override_query::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x10fb70u, 0x10fc25u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_object_function_override_query_detail
