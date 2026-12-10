#pragma once
// Boundary adapter for sound permutation played-bitmask reader, 21FED0
// (native_tu15_sound_perm_read_played_mask_systems.hpp).
// ABI: EDX = pitch_range_ptr, [ESP+4] = sound_def_ptr -> EAX = played_mask (RET 4).
// HALO2_REFERENCE_SOUND_PERM_READ_PLAYED_MASK=1 restores the translated body.
// HALO2_VERIFY_SOUND_PERM_READ_PLAYED_MASK=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_perm_read_played_mask_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_sound_perm_read_played_mask_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_perm_read_played_mask;
using Access = logic::sound_perm_read_played_mask::Access;
using Outcome = logic::sound_perm_read_played_mask::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_PERM_READ_PLAYED_MASK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_PERM_READ_PLAYED_MASK"); return v; }
enum Branch : unsigned {
    history_disabled_nonzero_block,
    history_disabled_zero_block,
    single_or_empty_perm,
    copied_mask_bytes,
    copied_mask_dwords,
    branch_count,
};
static_assert(unsigned(Outcome::copied_mask_dwords) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound perm read played mask"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x21fed1u, // sound_globals_read
    0x21fed8u, // classes_count_read
    0x21fee2u, // local_mask_zero_write
    0x21fee8u, // classes_block_ptr_read
    0x21fef2u, // classes_tag_datum_read
    0x21fef5u, // tag_instances_read
    0x21ff04u, // classes_def_ptr_read
    0x21ff08u, // arg_sound_def_read
    0x21ff0cu, // sound_class_index_read
    0x21ff10u, // class_entries_ptr_read
    0x21ff16u, // class_flags_read
    0x21ff22u, // perm_count_read
    0x21ff2cu, // bit_offset_read
    0x21ff30u, // sound_gestalt_read
    0x21ff40u, // bitmasks_base_read
    0x21ff51u, // copy_dword_read
    0x21ff51u, // copy_dword_write
    0x21ff58u, // copy_byte_read
    0x21ff58u, // copy_byte_write
    0x21ff5au, // local_mask_result_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_mask_result_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t pitch_range_ptr() const { return this->gp[edx]; }
    std::uint32_t esi_reg() const { return this->gp[esi]; }
    std::uint32_t edi_reg() const { return this->gp[edi]; }

    void push_ecx() { this->push(0x21fed0u, this->gp[ecx]); }
    void push_esi() { this->push(0x21fed7u, this->gp[esi]); }

    bool zero_eax_check_block(std::uint32_t count) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->flags.logic(count & count, 4);
        return !this->flags.zf;
    }

    std::uint32_t zero_block_ptr() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        return 0u;
    }

    std::uint32_t tag_entry_offset(std::uint32_t datum) {
        std::uint32_t idx = this->flags.logic(datum & logic::datum_index_mask, 4);
        idx = this->flags.shift(idx, logic::tag_entry_shift, 4);
        this->gp[ecx] = idx;
        return idx;
    }

    std::uint32_t sound_class_offset(std::uint8_t raw_class) {
        const std::uint32_t sext = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(raw_class)));
        this->gp[esi] = this->flags.product(sext, logic::sound_class_stride);
        return this->gp[esi];
    }

    bool is_history_disabled(std::uint8_t flags_byte) {
        const std::uint8_t shifted = std::uint8_t(this->flags.right(flags_byte, logic::disable_history_shift, 1, false));
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | shifted;
        this->flags.logic(shifted & logic::disable_history_mask, 1);
        return !this->flags.zf;
    }

    bool is_perm_count_le_one(std::uint16_t count) {
        this->flags.minus(count, logic::min_multi_perm_count, 2);
        return this->flags.zf || (this->flags.sf != this->flags.of);
    }

    std::uint32_t compute_byte_count_and_push_edi(std::uint16_t count) {
        std::uint32_t c = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(count)));
        c = this->flags.plus(c, 7u, 4);
        c = this->flags.right(c, 3u, 4, false);
        this->gp[ecx] = c;
        this->push(0x21ff3fu, this->gp[edi]);
        return c;
    }

    std::uint32_t prepare_copy_dwords(std::uint16_t bit_off, std::uint32_t base, std::uint32_t byte_count) {
        this->gp[eax] = byte_count;
        std::uint32_t src = this->flags.right(std::uint32_t(bit_off), 3u, 4, false);
        src = this->flags.plus(src, base, 4);
        this->gp[esi] = src;
        this->gp[ecx] = this->flags.right(byte_count, 2u, 4, false);
        this->gp[edi] = this->gp[esp] + 0x8u;
        return this->gp[ecx];
    }

    void step_dword() {
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xfffffffcu : 4u;
        this->gp[esi] += delta;
        this->gp[edi] += delta;
        --this->gp[ecx];
    }

    std::uint32_t prepare_copy_bytes() {
        this->gp[ecx] = this->flags.logic(this->gp[eax] & 3u, 4);
        return this->gp[ecx];
    }

    void step_byte() {
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xffffffffu : 1u;
        this->gp[esi] += delta;
        this->gp[edi] += delta;
        --this->gp[ecx];
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == sound_globals_read || a == classes_block_ptr_read || a == classes_tag_datum_read
            || a == classes_def_ptr_read || a == class_entries_ptr_read)
            this->gp[ecx] = value;
        else if (a == classes_count_read || a == tag_instances_read || a == arg_sound_def_read)
            this->gp[esi] = value;
        else if (a == sound_class_index_read)
            this->gp[esi] = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(value))));
        else if (a == class_flags_read)
            this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (value & 0xffu);
        else if (a == perm_count_read)
            this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | (value & 0xffffu);
        else if (a == bit_offset_read)
            this->gp[esi] = value & 0xffffu;
        else if (a == sound_gestalt_read) this->gp[edx] = value;
        else if (a == bitmasks_base_read) this->gp[edi] = value;
        else if (a == local_mask_result_read) this->gp[eax] = value;
    }

    void finish(bool pop_edi_reg) {
        if (pop_edi_reg) this->gp[edi] = this->pop(0x21ff5eu);
        this->gp[esi] = this->pop(0x21ff5fu);
        this->gp[ecx] = this->pop(0x21ff60u);
        this->ret(0x21ff61u, logic::ret_pop_bytes);
        this->publish(0x21ff61u);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_perm_read_played_mask::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x21fed0u, 0x21ff61u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_perm_read_played_mask_detail
