#pragma once
// Boundary adapter for sound permutation next-played reader, 21FDE0
// (native_tu15_sound_perm_get_next_played_systems.hpp).
// ABI: [ESP+4] = pitch_range_ptr, [ESP+8] = sound_def_ptr -> EAX = index or -1 (RET 8).
// HALO2_REFERENCE_SOUND_PERM_GET_NEXT_PLAYED=1 restores the translated body.
// HALO2_VERIFY_SOUND_PERM_GET_NEXT_PLAYED=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_perm_get_next_played_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_sound_perm_get_next_played_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_perm_get_next_played;
using Access = logic::sound_perm_get_next_played::Access;
using Outcome = logic::sound_perm_get_next_played::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_PERM_GET_NEXT_PLAYED"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_PERM_GET_NEXT_PLAYED"); return v; }
enum Branch : unsigned {
    history_disabled_nonzero_block,
    history_disabled_zero_block,
    read_nonzero_block,
    read_zero_block,
    branch_count,
};
static_assert(unsigned(Outcome::read_zero_block) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound perm get next played"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x21fde0u, // sound_globals_read
    0x21fde5u, // classes_count_read
    0x21fdefu, // classes_block_ptr_read
    0x21fdf9u, // classes_tag_datum_read
    0x21fdfcu, // tag_instances_read
    0x21fe0au, // classes_def_ptr_read
    0x21fe0eu, // arg_sound_def_read
    0x21fe12u, // sound_class_index_read
    0x21fe16u, // class_entries_ptr_read
    0x21fe1cu, // class_flags_read
    0x21fe27u, // arg_pitch_range_read
    0x21fe2bu, // next_played_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::next_played_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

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
        this->gp[eax] = (this->gp[eax] & ~0xffu) | shifted;
        this->flags.logic(shifted & logic::disable_history_mask, 1);
        return !this->flags.zf;
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == sound_globals_read || a == classes_block_ptr_read || a == classes_tag_datum_read || a == arg_sound_def_read)
            this->gp[eax] = value;
        else if (a == classes_count_read || a == tag_instances_read || a == arg_pitch_range_read)
            this->gp[ecx] = value;
        else if (a == classes_def_ptr_read || a == class_entries_ptr_read)
            this->gp[edx] = value;
        else if (a == sound_class_index_read)
            this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(value))));
        else if (a == class_flags_read)
            this->gp[eax] = (this->gp[eax] & ~0xffu) | (value & 0xffu);
        else if (a == next_played_read)
            this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(value))));
    }

    void finish_read() {
        this->ret(0x21fe2fu, logic::ret_pop_bytes);
        this->publish(0x21fe2fu);
    }

    void finish_disabled() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::invalid_perm_index, 4);
        this->ret(0x21fe35u, logic::ret_pop_bytes);
        this->publish(0x21fe35u);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_perm_get_next_played::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x21fde0u, 0x21fe35u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_perm_get_next_played_detail
