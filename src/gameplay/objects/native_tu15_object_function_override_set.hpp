#pragma once
// Boundary adapter for object function override setter, 10FC30
// (native_tu15_object_function_override_set_systems.hpp).
// ABI: XMM4 = duration_seconds, [ESP+4] = object_handle, [ESP+8] = func_name,
//      [ESP+0xC] = target_value -> RET 12.
// HALO2_REFERENCE_OBJECT_FUNCTION_OVERRIDE_SET=1 restores the translated body.
// HALO2_VERIFY_OBJECT_FUNCTION_OVERRIDE_SET=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/objects/native_tu15_object_function_override_set_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include <bit>
#include <cstddef>
#include <xmmintrin.h>

namespace halo2::native_object_function_override_set_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_function_override_set;
using Access = logic::object_function_override_set::Access;
using Outcome = logic::object_function_override_set::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBJECT_FUNCTION_OVERRIDE_SET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBJECT_FUNCTION_OVERRIDE_SET"); return v; }
enum Branch : unsigned {
    invalid_object_handle,
    zero_function_name,
    invalid_function_name,
    updated_existing_slot,
    allocated_free_slot,
    evicted_oldest_slot,
    branch_count,
};
static_assert(unsigned(Outcome::evicted_oldest_slot) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object function override set"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x10fc30u, // frame_period_read
    0x10fc3cu, // arg_object_handle_read
    0x10fc4du, // arg_func_name_read
    0x10fc6cu, // local_slot_init_write
    0x10fc77u, // arg_target_val_read
    0x10fc7du, // local_cur_val_read
    0x10fc88u, // local_slot_read
    0x10fc8fu, // globals_ptr_read
    0x10fca7u, // alloc_handle_read
    0x10fcacu, // alloc_start_tick_read
    0x10fccdu, // reload_object_handle_read
    0x10fcd1u, // reload_func_name_read
    0x10fcdfu, // obj_table_ptr_read
    0x10fce4u, // obj_table_data_read
    0x10fce7u, // obj_header_ptr_read
    0x10fcebu, // slot_handle_write
    0x10fcf8u, // game_time_ptr_read
    0x10fcfeu, // entry_func_name_write
    0x10fd00u, // entry_start_val_write
    0x10fd0bu, // entry_target_val_write
    0x10fd10u, // current_tick_read
    0x10fd13u, // entry_start_tick_write
    0x10fd1cu, // ticks_per_second_read
    0x10fd28u, // local_float_spill_write
    0x10fd2eu, // local_float_spill_read
    0x10fd32u, // local_int_spill_write
    0x10fd36u, // local_int_spill_read
    0x10fd3au, // entry_duration_write
    0x10fd3du, // obj_flags_read
    0x10fd3du, // obj_flags_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::obj_flags_write) + 1u);

template<class State, class Query> struct Adapter : Port<State> {
    Query query;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Query q)
        : Port<State>(s, c, t, {}), query(q) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    void scale_duration(std::uint32_t period_bits) {
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[4], scalar(period_bits));
    }

    void sub_esp_push_ebx() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x10fc3bu, this->gp[ebx]);
    }

    bool push_ebp_check_invalid_handle(std::uint32_t obj_handle) {
        this->push(0x10fc40u, this->gp[ebp]);
        this->gp[ebp] = this->flags.logic(this->gp[ebp] | logic::invalid_handle, 4);
        this->flags.minus(obj_handle, this->gp[ebp], 4);
        return this->flags.zf;
    }

    void push_esi() { this->push(0x10fc4cu, this->gp[esi]); }

    bool is_zero_name(std::uint32_t func_name) {
        this->flags.logic(func_name & func_name, 4);
        return this->flags.zf;
    }

    bool is_invalid_name(std::uint32_t func_name) {
        this->flags.minus(func_name, this->gp[ebp], 4);
        return this->flags.zf;
    }

    void push_query_args(std::uint32_t func_name) {
        this->gp[eax] = this->gp[esp] + 0xcu;
        this->push(0x10fc65u, this->gp[eax]);
        this->gp[ecx] = this->gp[esp] + 0x14u;
        this->push(0x10fc6au, this->gp[ecx]);
        this->push(0x10fc6bu, func_name);
    }

    void call_override_query() {
        this->call(0x10fc70u, 0x10fc75u, 0x10fb70u, query);
    }

    bool check_query_found() {
        const std::uint32_t al = this->gp[eax] & 0xffu;
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }

    void set_target_val(std::uint32_t bits) { this->s.xmm[1] = scalar(bits); }
    void set_start_val(std::uint32_t cur_bits, bool had_override) {
        this->s.xmm[0] = scalar(cur_bits);
        if (!had_override) this->s.xmm[0] = this->s.xmm[1];
    }

    std::uint32_t start_val_bits() const { return scalar_bits(this->s.xmm[0]); }
    std::uint32_t target_val_bits() const { return scalar_bits(this->s.xmm[1]); }

    bool is_invalid_slot(std::uint32_t slot) {
        this->flags.minus(slot, this->gp[ebp], 4);
        return this->flags.zf;
    }

    void push_edi() { this->push(0x10fc8eu, this->gp[edi]); }

    void init_slot_scan(std::uint32_t globals) {
        this->gp[ebx] = logic::oldest_tick_init;
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[edx] = globals + offsetof(logic::OverrideEntry, start_tick);
        this->gp[esi] = globals + logic::handle_table_offset;
    }

    bool is_free_slot_handle(std::uint32_t handle) {
        this->flags.minus(handle, logic::invalid_handle, 4);
        return this->flags.zf;
    }

    void update_oldest_slot(std::uint32_t st, std::uint32_t scan_idx) {
        this->flags.minus(st, this->gp[ebx], 4);
        if (this->flags.sf != this->flags.of) {
            this->gp[ebx] = st;
            this->gp[ebp] = scan_idx;
        }
    }

    bool advance_slot_scan(std::uint32_t &scan_idx, std::uint32_t &handle_ptr, std::uint32_t &tick_ptr) {
        scan_idx = this->flags.increment(scan_idx, 4, false);
        this->gp[eax] = scan_idx;
        handle_ptr = this->flags.plus(handle_ptr, 4u, 4);
        this->gp[esi] = handle_ptr;
        tick_ptr = this->flags.plus(tick_ptr, logic::entry_stride, 4);
        this->gp[edx] = tick_ptr;
        this->flags.minus(scan_idx, logic::override_slot_count, 4);
        return this->flags.cf;
    }

    std::uint32_t resolve_allocated_slot(bool found_free, std::uint32_t scan_idx) {
        if (found_free) {
            this->flags.minus(scan_idx, logic::invalid_handle, 4);
            this->gp[ecx] = scan_idx;
            if (this->flags.zf) this->gp[ecx] = this->gp[ebp];
        } else {
            this->gp[ecx] = this->gp[ebp];
        }
        return this->gp[ecx];
    }

    std::uint32_t compute_object_header_index3(std::uint32_t handle) {
        std::uint32_t idx = this->flags.logic(handle & logic::handle_index_mask, 4);
        this->gp[eax] = idx;
        const std::uint32_t idx3 = idx + idx * 2u;
        this->gp[edx] = idx3;
        return idx3;
    }

    std::uint32_t compute_entry_ptr(std::uint32_t globals, std::uint32_t slot) {
        const std::uint32_t idx5 = slot + slot * 4u;
        this->gp[ecx] = idx5;
        this->gp[eax] = globals + idx5 * 4u;
        return this->gp[eax];
    }

    bool zero_and_compare_duration() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[4], false);
        return this->flags.cf || this->flags.zf;
    }

    void pop_edi_and_select_duration(bool keep_duration) {
        this->gp[edi] = this->pop(0x10fd16u);
        if (keep_duration) this->s.xmm[0] = this->s.xmm[4];
    }

    std::uint32_t compute_duration_ticks_float(std::uint16_t tps_raw) {
        const std::int32_t tps = std::int32_t(std::bit_cast<std::int16_t>(tps_raw));
        this->gp[ecx] = std::uint32_t(tps);
        this->s.xmm[1] = _mm_cvtsi32_ss(this->s.xmm[1], tps);
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        return scalar_bits(this->s.xmm[1]);
    }

    std::uint32_t x87_round_to_int(std::uint32_t float_bits) {
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(float_bits)));
        this->s.fp.status &= ~0x200u;
        return physics_contact_runtime_detail::integer_spill(this->s.fp.st(0), this->s.fp.status);
    }

    std::uint8_t set_override_flag_bit(std::uint8_t flags_byte) {
        return std::uint8_t(this->flags.logic(flags_byte | logic::object_override_flag_bit, 1));
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arg_object_handle_read || a == reload_object_handle_read) this->gp[ebx] = value;
        else if (a == arg_func_name_read || a == reload_func_name_read || a == current_tick_read) this->gp[esi] = value;
        else if (a == local_slot_read || a == alloc_start_tick_read || a == game_time_ptr_read || a == local_int_spill_read) this->gp[ecx] = value;
        else if (a == globals_ptr_read) this->gp[edi] = value;
        else if (a == obj_table_ptr_read || a == obj_table_data_read) this->gp[eax] = value;
        else if (a == obj_header_ptr_read) this->gp[edx] = value;
        else if (a == ticks_per_second_read)
            this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
    }

    void stored(Access a, std::uint32_t, std::uint32_t) {
        if (a == Access::local_int_spill_write) this->s.fp.pop();
    }

    void finish(bool pop_esi_reg) {
        if (pop_esi_reg) this->gp[esi] = this->pop(0x10fd44u);
        this->gp[ebp] = this->pop(0x10fd45u);
        this->gp[ebx] = this->pop(0x10fd46u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x10fd4au, logic::ret_pop_bytes);
        this->publish(0x10fd4au);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::object_function_override_set::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Query>
bool bridge(State &s, Reference reference, Query query) {
    return run_owner(s, 0x10fc30u, 0x10fd4au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Query>(v, c, t, query);
        });
}
} // namespace halo2::native_object_function_override_set_detail
