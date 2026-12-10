#pragma once
// Boundary adapter for AI object active prop flag finder, 26EEF0
// (native_tu15_ai_object_find_active_prop_flag_systems.hpp).
// ABI: AL = found_bool (EAX = object_handle, [ESP+4] = out_word_ptr) -> RET 4.
// HALO2_REFERENCE_AI_OBJECT_FIND_ACTIVE_PROP_FLAG=1 restores the translated body.
// HALO2_VERIFY_AI_OBJECT_FIND_ACTIVE_PROP_FLAG=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_ai_object_find_active_prop_flag_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_object_find_active_prop_flag_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ai_object_find_active_prop_flag;
using Access = logic::ai_object_find_active_prop_flag::Access;
using Outcome = logic::ai_object_find_active_prop_flag::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_FIND_ACTIVE_PROP_FLAG"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_FIND_ACTIVE_PROP_FLAG"); return v; }
enum Branch : unsigned {
    flag_bit_clear_null_out,
    flag_bit_clear_write_invalid,
    empty_or_no_match,
    matched_valid_null_out,
    matched_valid_write_value,
    branch_count,
};
static_assert(unsigned(Outcome::matched_valid_write_value) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object find active prop flag"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x26eef0u, // objects_table_read
    0x26eef6u, // objects_data_read
    0x26ef01u, // object_ptr_read
    0x26ef05u, // object_flags_read
    0x26ef19u, // prop_block_size_read
    0x26ef21u, // prop_block_offset_read
    0x26ef42u, // entry_word_scan_read
    0x26ef59u, // entry_word_accept_read
    0x26ef77u, // arg_out_ptr_read
    0x26ef83u, // out_value_write
    0x26ef8au, // out_invalid_write
};

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t current_esp() const { return this->gp[esp]; }
    std::uint16_t result_word() const { return static_cast<std::uint16_t>(this->gp[ebx] & 0xffffu); }

    std::uint32_t compute_object_slot_offset(std::uint32_t mask) {
        this->gp[eax] = this->flags.logic(this->gp[eax] & mask, 4);
        this->gp[eax] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[eax] * 4u;
    }

    bool save_ebx_and_test_flag_bit(std::uint32_t flags_byte) {
        this->push(0x26ef0bu, this->gp[ebx]);
        const std::uint8_t shifted = static_cast<std::uint8_t>(this->flags.right(flags_byte & 0xffu, 2u, 1, false));
        this->gp[edx] = (this->gp[edx] & 0xffffff00u) | shifted;
        const std::uint8_t al = static_cast<std::uint8_t>(this->gp[eax] & 0xffu);
        const std::uint8_t zero = static_cast<std::uint8_t>(this->flags.logic(al ^ al, 1));
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | zero;
        this->gp[ebx] = this->flags.logic(this->gp[ebx] | 0xffffffffu, 4);
        this->flags.logic(shifted & 1u, 1);
        return !this->flags.zf;
    }

    void save_esi() { this->push(0x26ef20u, this->gp[esi]); }

    bool prepare_scan_loop(std::uint32_t obj, std::uint32_t limit) {
        this->push(0x26ef28u, this->gp[edi]);
        this->gp[edx] = this->flags.right(this->gp[edx], 3u, 4, false);
        this->gp[esi] = this->flags.plus(this->gp[esi], obj, 4);
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        this->flags.logic(this->gp[edx] & this->gp[edx], 4);
        this->gp[ebx] = limit;
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    void save_ebp_and_clear_ecx() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->push(0x26ef3bu, this->gp[ebp]);
    }

    std::uint32_t current_entry_word_address() const {
        return 4u + this->gp[esi] + this->gp[ecx] * 8u;
    }

    void clear_ebp() {
        this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebp], 4);
    }

    bool test_entry_mask_nonzero(std::uint32_t mask) {
        this->flags.logic(this->gp[ebp] & mask, 4);
        return !this->flags.cf && !this->flags.zf;
    }

    bool advance_scan_index() {
        this->gp[edi] = this->flags.increment(this->gp[edi], 4, false);
        const std::uint16_t di = static_cast<std::uint16_t>(this->gp[edi] & 0xffffu);
        this->gp[ecx] = static_cast<std::uint32_t>(static_cast<std::int32_t>(std::bit_cast<std::int16_t>(di)));
        this->flags.minus(this->gp[ecx], this->gp[edx], 4);
        return this->flags.sf != this->flags.of;
    }

    bool accept_if_below_limit(std::uint32_t limit) {
        this->gp[edx] = (this->gp[edx] & 0xffff0000u) | (this->gp[ecx] & 0xffffu);
        const std::uint16_t dx_shifted = static_cast<std::uint16_t>(this->flags.right(this->gp[edx] & 0xffffu, 3u, 2, false));
        this->gp[edx] = (this->gp[edx] & 0xffff0000u) | dx_shifted;
        this->flags.minus(dx_shifted, limit, 2);
        if (!this->flags.cf) return false;
        const std::uint16_t cx_shifted = static_cast<std::uint16_t>(this->flags.right(this->gp[ecx] & 0xffffu, 3u, 2, false));
        this->gp[ecx] = (this->gp[ecx] & 0xffff0000u) | cx_shifted;
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | 1u;
        this->gp[ebx] = this->gp[ecx];
        return true;
    }

    void restore_ebp() { this->gp[ebp] = this->pop(0x26ef74u); }
    void restore_edi_esi() {
        this->gp[edi] = this->pop(0x26ef75u);
        this->gp[esi] = this->pop(0x26ef76u);
    }

    bool test_out_ptr_nonzero(std::uint32_t ptr) {
        this->flags.logic(ptr & ptr, 4);
        return !this->flags.zf;
    }

    bool test_result_nonzero() {
        const std::uint8_t al = static_cast<std::uint8_t>(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }

    void finish_after_valid_write() {
        this->gp[ebx] = this->pop(0x26ef86u);
        this->ret(0x26ef87u, 4u);
        this->publish(0x26ef87u);
    }

    void finish_common() {
        this->gp[ebx] = this->pop(0x26ef8fu);
        this->ret(0x26ef90u, 4u);
        this->publish(0x26ef90u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == objects_table_read || a == object_ptr_read || a == arg_out_ptr_read) this->gp[ecx] = value;
        else if (a == objects_data_read) this->gp[edx] = value;
        else if (a == object_flags_read) this->gp[edx] = (this->gp[edx] & 0xffffff00u) | (value & 0xffu);
        else if (a == prop_block_size_read) {
            this->gp[edx] = static_cast<std::uint32_t>(
                static_cast<std::int32_t>(std::bit_cast<std::int16_t>(static_cast<std::uint16_t>(value))));
        } else if (a == prop_block_offset_read) {
            this->gp[esi] = static_cast<std::uint32_t>(
                static_cast<std::int32_t>(std::bit_cast<std::int16_t>(static_cast<std::uint16_t>(value))));
        } else if (a == entry_word_scan_read) {
            this->gp[ebp] = (this->gp[ebp] & 0xffff0000u) | (value & 0xffffu);
        } else if (a == entry_word_accept_read) {
            this->gp[ecx] = value & 0xffffu;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ai_object_find_active_prop_flag::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x26eef0u, 0x26ef90u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ai_object_find_active_prop_flag_detail
