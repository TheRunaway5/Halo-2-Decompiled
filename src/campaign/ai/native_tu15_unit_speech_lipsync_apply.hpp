#pragma once
// Boundary adapter for unit speech lipsync applier, 110B60
// (native_tu15_unit_speech_lipsync_apply_systems.hpp).
// ABI: ECX = unit_handle, [ESP+4] = sound_handle, [ESP+8] = lipsync_data_ptr,
//      [ESP+0xC] = playback_time -> RET 12.
// HALO2_REFERENCE_UNIT_SPEECH_LIPSYNC_APPLY=1 restores the translated body.
// HALO2_VERIFY_UNIT_SPEECH_LIPSYNC_APPLY=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_unit_speech_lipsync_apply_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_unit_speech_lipsync_apply_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_unit_speech_lipsync_apply;
using Access = logic::unit_speech_lipsync_apply::Access;
using Outcome = logic::unit_speech_lipsync_apply::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_SPEECH_LIPSYNC_APPLY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_SPEECH_LIPSYNC_APPLY"); return v; }
enum Branch : unsigned {
    invalid_track_slot,
    applied_cinematic_inactive,
    applied_override_false,
    applied_override_true,
    branch_count,
};
static_assert(unsigned(Outcome::applied_override_true) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit speech lipsync apply"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x110b61u, // object_table_read
    0x110b67u, // object_data_read
    0x110b6au, // default_rate_read
    0x110b7cu, // object_ptr_read
    0x110b80u, // tag_instances_read
    0x110b87u, // anim_offset_read
    0x110b90u, // unit_tag_datum_read
    0x110b9au, // unit_def_ptr_read
    0x110b9eu, // local_rate_default_write
    0x110ba4u, // unit_def_rate_read
    0x110bacu, // zero_float_read
    0x110bb5u, // local_rate_override_write
    0x110bbbu, // track_slot_read
    0x110bc0u, // arg_sound_handle_read
    0x110bc4u, // sound_handle_write
    0x110bc9u, // cinematic_globals_read
    0x110bcfu, // cinematic_active_read
    0x110bd7u, // local_override_clear_write
    0x110be7u, // local_override_set_write
    0x110becu, // local_override_reload_read
    0x110bf0u, // local_rate_reload_read
    0x110bf4u, // arg_playback_time_read
    0x110bf9u, // arg_lipsync_data_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_lipsync_data_read) + 1u);

template<class State, class Route, class EvalLipsync> struct Adapter : Port<State> {
    Route &route;
    EvalLipsync &eval_lipsync;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, EvalLipsync &el)
        : Port<State>(s, c, t, {}), route(r), eval_lipsync(el) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t xmm0_bits() const { return scalar_bits(this->s.xmm[0]); }

    void push_ecx_slot() { this->push(0x110b60u, this->gp[ecx]); }
    void push_esi() { this->push(0x110b86u, this->gp[esi]); }

    std::uint32_t load_default_rate_and_entry_offset(std::uint32_t def_rate, std::uint32_t mask) {
        this->s.xmm[0] = scalar(def_rate);
        std::uint32_t idx = this->flags.logic(this->gp[ecx] & mask, 4);
        this->gp[eax] = idx + idx * 2u;
        return this->gp[eax] * 4u;
    }

    std::uint32_t resolve_anim_ptr(std::uint32_t unit, std::uint16_t anim_off16) {
        const std::uint32_t off = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(anim_off16)));
        this->gp[esi] = this->flags.plus(off, unit, 4);
        return this->gp[esi];
    }

    std::uint32_t compute_tag_offset(std::uint32_t datum, std::uint32_t mask, std::uint32_t shift) {
        std::uint32_t idx = this->flags.logic(datum & mask, 4);
        idx = this->flags.shift(idx, shift, 4);
        this->gp[eax] = idx;
        return idx;
    }

    bool load_and_is_positive_rate(std::uint32_t rate_bits, std::uint32_t zero_bits) {
        this->s.xmm[0] = scalar(rate_bits);
        this->flags.scalar_compare(this->s.xmm[0], scalar(zero_bits), false);
        return !this->flags.cf && !this->flags.zf;
    }

    bool is_invalid_track(std::uint16_t track, std::uint16_t invalid_val) {
        this->flags.minus(track, invalid_val, 2);
        return this->flags.zf;
    }

    bool is_byte_nonzero(std::uint8_t b) {
        this->flags.logic(b & b, 1);
        return !this->flags.zf;
    }

    bool call_cinematic_check(std::uint32_t target) {
        this->call_routed(route, 0x110bdeu, 0x110be3u, target);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }

    void push_flag_arg(std::uint32_t flag_word) { this->push(0x110bf8u, flag_word); }

    void call_lipsync_eval(std::uint32_t data_ptr, std::uint32_t rate_word, std::uint32_t time_word, std::uint32_t lipsync_hdr) {
        this->gp[eax] = data_ptr;
        this->push(0x110bfdu, rate_word);
        this->push(0x110bfeu, time_word);
        this->gp[edx] = lipsync_hdr;
        this->call(0x110c02u, 0x110c07u, 0x110520u, eval_lipsync);
    }

    void finish() {
        this->gp[esi] = this->pop(0x110c07u);
        this->gp[ecx] = this->pop(0x110c08u);
        this->ret(0x110c09u, logic::ret_pop_bytes);
        this->publish(0x110c09u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == object_table_read || a == object_data_read || a == tag_instances_read ||
            a == cinematic_globals_read || a == arg_playback_time_read)
            this->gp[edx] = value;
        else if (a == object_ptr_read || a == unit_tag_datum_read || a == unit_def_ptr_read ||
                 a == arg_sound_handle_read || a == local_override_reload_read || a == arg_lipsync_data_read)
            this->gp[eax] = value;
        else if (a == anim_offset_read)
            this->gp[esi] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == cinematic_active_read)
            this->gp[eax] = (this->gp[eax] & ~0xffu) | (value & 0xffu);
        else if (a == local_rate_reload_read)
            this->gp[ecx] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_speech_lipsync_apply::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class EvalLipsync>
bool bridge(State &s, Reference reference, Route route, EvalLipsync eval_lipsync) {
    return run_owner(s, 0x110b60u, 0x110c09u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route, EvalLipsync>(v, c, t, route, eval_lipsync); });
}
} // namespace halo2::native_unit_speech_lipsync_apply_detail
