#pragma once
// Boundary adapter for sound permutation played-bitmask writer, 21FF70
// (native_tu15_sound_perm_write_played_mask_systems.hpp).
// ABI: EDX = pitch_range_ptr, [ESP+4] = sound_def_ptr, [ESP+8] = mask_value -> RET 8.
// HALO2_REFERENCE_SOUND_PERM_WRITE_PLAYED_MASK=1 restores the translated body.
// HALO2_VERIFY_SOUND_PERM_WRITE_PLAYED_MASK=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_perm_write_played_mask_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_sound_perm_write_played_mask_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_perm_write_played_mask;
using Access = logic::sound_perm_write_played_mask::Access;
using Outcome = logic::sound_perm_write_played_mask::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_PERM_WRITE_PLAYED_MASK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_PERM_WRITE_PLAYED_MASK"); return v; }
enum Branch : unsigned {
    history_disabled_nonzero_block,
    history_disabled_zero_block,
    single_or_empty_perm,
    wrote_mask_bytes,
    wrote_mask_dwords,
    branch_count,
};
static_assert(unsigned(Outcome::wrote_mask_dwords) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound perm write played mask"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x21ff70u, // sound_globals_read
    0x21ff75u, // classes_count_read
    0x21ff7fu, // classes_block_ptr_read
    0x21ff89u, // classes_tag_datum_read
    0x21ff8cu, // tag_instances_read
    0x21ff9au, // classes_def_ptr_read
    0x21ff9eu, // arg_sound_def_read
    0x21ffa2u, // sound_class_index_read
    0x21ffa6u, // class_entries_ptr_read
    0x21ffacu, // class_flags_read
    0x21ffb8u, // perm_count_read
    0x21ffc4u, // bit_offset_read
    0x21ffc8u, // sound_gestalt_read
    0x21ffd1u, // bitmasks_base_read
    0x21ffe8u, // copy_dword_read
    0x21ffe8u, // copy_dword_write
    0x21ffefu, // copy_byte_read
    0x21ffefu, // copy_byte_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::copy_byte_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t pitch_range_ptr() const { return this->gp[edx]; }
    std::uint32_t esi_reg() const { return this->gp[esi]; }
    std::uint32_t edi_reg() const { return this->gp[edi]; }

    bool has_classes_block(std::uint32_t count) {
        this->flags.logic(count & count, 4);
        return !this->flags.zf;
    }

    std::uint32_t zero_block_ptr() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        return 0u;
    }

    std::uint32_t tag_entry_offset(std::uint32_t datum) {
        std::uint32_t idx = this->flags.logic(datum & logic::datum_index_mask, 4);
        idx = this->flags.shift(idx, logic::tag_entry_shift, 4);
        this->gp[eax] = idx;
        return idx;
    }

    std::uint32_t sound_class_offset(std::uint8_t raw_class) {
        const std::uint32_t sext = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(raw_class)));
        this->gp[ecx] = this->flags.product(sext, logic::sound_class_stride);
        return this->gp[ecx];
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

    void push_esi_edi() {
        this->push(0x21ffc2u, this->gp[esi]);
        this->push(0x21ffc3u, this->gp[edi]);
    }

    void sext_perm_count(std::uint16_t count) {
        this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(count)));
    }

    std::uint32_t prepare_copy_dwords(std::uint16_t count, std::uint16_t bit_off, std::uint32_t base) {
        std::uint32_t c = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(count)));
        c = this->flags.plus(c, 7u, 4);
        c = this->flags.right(c, 3u, 4, false);
        std::uint32_t dst = this->flags.right(std::uint32_t(bit_off), 3u, 4, false);
        dst = this->flags.plus(dst, base, 4);
        this->gp[edi] = dst;
        this->gp[eax] = c;
        this->gp[ecx] = this->flags.right(c, 2u, 4, false);
        this->gp[esi] = this->gp[esp] + 0x10u;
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
            || a == classes_def_ptr_read || a == class_entries_ptr_read || a == bitmasks_base_read)
            this->gp[eax] = value;
        else if (a == classes_count_read || a == tag_instances_read || a == arg_sound_def_read)
            this->gp[ecx] = value;
        else if (a == sound_class_index_read)
            this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(value))));
        else if (a == class_flags_read)
            this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (value & 0xffu);
        else if (a == perm_count_read)
            this->gp[eax] = (this->gp[eax] & ~0xffffu) | (value & 0xffffu);
        else if (a == bit_offset_read)
            this->gp[edi] = value & 0xffffu;
        else if (a == sound_gestalt_read) this->gp[edx] = value;
    }

    void finish(bool pop_saved) {
        if (pop_saved) {
            this->gp[edi] = this->pop(0x21fff1u);
            this->gp[esi] = this->pop(0x21fff2u);
        }
        this->ret(0x21fff3u, logic::ret_pop_bytes);
        this->publish(0x21fff3u);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_perm_write_played_mask::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x21ff70u, 0x21fff3u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_perm_write_played_mask_detail
