#pragma once
// Boundary adapter for unit speech mouth & lipsync updater, 18F510
// (native_tu15_unit_speech_update_mouth_and_lipsync_systems.hpp).
// ABI: EDI = sound_tag_datum, [ESP+4] = unit_handle, [ESP+8] = pitch_range_idx,
//      [ESP+0xC] = perm_idx, [ESP+0x10] = playback_time -> RET 16.
// HALO2_REFERENCE_UNIT_SPEECH_UPDATE_MOUTH_AND_LIPSYNC=1 restores the translated body.
// HALO2_VERIFY_UNIT_SPEECH_UPDATE_MOUTH_AND_LIPSYNC=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_unit_speech_update_mouth_and_lipsync_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_unit_speech_update_mouth_and_lipsync_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_unit_speech_update_mouth_and_lipsync;
using Access = logic::unit_speech_update_mouth_and_lipsync::Access;
using Outcome = logic::unit_speech_update_mouth_and_lipsync::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_SPEECH_UPDATE_MOUTH_AND_LIPSYNC"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_SPEECH_UPDATE_MOUTH_AND_LIPSYNC"); return v; }
enum Branch : unsigned {
    flag_bit1_set,
    class_flag_clear,
    invalid_extra_info,
    null_extra_entry,
    resource_unavailable,
    updated_speech,
    branch_count,
};
static_assert(unsigned(Outcome::updated_speech) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit speech update mouth and lipsync"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x18f510u, // tag_instances_read
    0x18f51eu, // arg_perm_idx_read
    0x18f526u, // sound_def_read
    0x18f52au, // sound_flags_read
    0x18f534u, // sound_class_read
    0x18f53fu, // class_flags_read
    0x18f54cu, // extra_info_idx_read
    0x18f55au, // sound_gestalt_check_read
    0x18f564u, // extra_infos_ptr_read
    0x18f583u, // extra_cached_count_read
    0x18f588u, // first_pitch_range_read
    0x18f58cu, // arg_pitch_range_idx_read
    0x18f590u, // sound_gestalt_update_read
    0x18f596u, // pitch_ranges_ptr_read
    0x18f599u, // arg_playback_time_float_read
    0x18f59fu, // sample_rate_scale_read
    0x18f5afu, // local_scaled_float_write
    0x18f5b5u, // local_scaled_float_x87_read
    0x18f5b9u, // local_sample_int_write
    0x18f5bdu, // local_sample_int_read
    0x18f5cbu, // arg_unit_handle_aperture_read
    0x18f5d4u, // pr_first_perm_read
    0x18f5d8u, // arg_playback_time_dispatch_read
    0x18f5dcu, // perms_ptr_read
    0x18f5dfu, // arg_unit_handle_dispatch_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_unit_handle_dispatch_read) + 1u);

template<class State, class Route, class ReadMouth, class StepAperture, class DispatchLipsync>
struct Adapter : Port<State> {
    Route &route;
    ReadMouth &read_mouth;
    StepAperture &step_aperture;
    DispatchLipsync &dispatch_lipsync;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r,
            ReadMouth &rm, StepAperture &sa, DispatchLipsync &dl)
        : Port<State>(s, c, t, {}), route(r), read_mouth(rm), step_aperture(sa), dispatch_lipsync(dl) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t xmm0_bits() const { return scalar_bits(this->s.xmm[0]); }

    std::uint32_t mask_sound_datum_and_push_ebp(std::uint32_t mask) {
        this->gp[eax] = this->flags.logic(this->gp[edi] & mask, 4);
        this->push(0x18f51du, this->gp[ebp]);
        return this->gp[eax];
    }

    std::uint32_t shift_tag_and_push_esi(std::uint32_t masked, std::uint32_t shift) {
        this->gp[eax] = this->flags.shift(masked, shift, 4);
        this->push(0x18f525u, this->gp[esi]);
        return this->gp[eax];
    }

    bool has_skip_flag(std::uint8_t flags_byte, std::uint8_t mask) {
        this->flags.logic(flags_byte & mask, 1);
        return !this->flags.zf;
    }

    std::uint32_t call_sound_class_lookup(std::uint8_t sclass, std::uint32_t target) {
        const std::uint32_t sext = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(sclass)));
        this->gp[edx] = (this->gp[edx] & 0xffff0000u) | (sext & 0xffffu);
        this->push(0x18f539u, this->gp[edx]);
        this->call_routed(route, 0x18f53au, 0x18f53fu, target);
        return this->gp[eax];
    }

    bool class_enables_speech(std::uint8_t cflags, std::uint8_t shift) {
        const std::uint8_t shifted = std::uint8_t(this->flags.right(cflags, shift, 1, false));
        this->gp[eax] = (this->gp[eax] & ~0xffu) | shifted;
        this->flags.logic(shifted & 1u, 1);
        return !this->flags.zf;
    }

    bool is_invalid_extra_info(std::uint16_t extra_idx, std::uint16_t invalid_val) {
        this->flags.minus(extra_idx, invalid_val, 2);
        return this->flags.zf;
    }

    void push_ebx_and_sext_extra(std::uint16_t extra_idx) {
        this->push(0x18f560u, this->gp[ebx]);
        this->gp[ebx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(extra_idx)));
    }

    std::uint32_t compute_extra_entry_ptr(std::uint32_t extras, std::uint32_t stride) {
        std::uint32_t off = this->flags.product(this->gp[ebx], stride);
        this->gp[ebx] = this->flags.plus(off, extras, 4);
        return this->gp[ebx];
    }

    bool is_zero_entry() const { return this->flags.zf; }

    bool call_resource_ready_check(std::uint32_t key_ptr, std::uint32_t mode, std::uint32_t target) {
        this->gp[ecx] = key_ptr;
        this->gp[eax] = mode;
        this->call_routed(route, 0x18f57au, 0x18f57fu, target);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }

    bool is_positive_cached_count(std::uint32_t count) {
        this->flags.minus(count, 0u, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    std::uint32_t scale_time_and_resolve_pr(std::uint16_t first_pr, std::uint32_t pr_idx,
                                            std::uint32_t pr_base, std::uint32_t time_bits, std::uint32_t scale_bits) {
        this->s.xmm[0] = scalar(time_bits);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], scalar(scale_bits));
        const std::uint32_t fp = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(first_pr)));
        std::uint32_t sum = this->flags.plus(fp, pr_idx, 4);
        this->gp[eax] = sum + sum * 2u;
        this->gp[ebx] = pr_base + this->gp[eax] * 4u;
        return this->gp[ebx];
    }

    std::uint32_t x87_round_to_int(std::uint32_t scaled_bits) {
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(scaled_bits)));
        this->s.fp.status &= ~0x200u;
        const std::uint32_t rounded = native_tu15_x87::integer_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return rounded;
    }

    void call_read_mouth_sample(std::uint32_t sample_arg, std::uint32_t perm_idx) {
        this->push(0x18f5c1u, sample_arg);
        this->gp[ecx] = perm_idx;
        this->gp[eax] = this->gp[edi];
        this->call(0x18f5c6u, 0x18f5cbu, 0x21f860u, read_mouth);
    }

    void call_step_mouth_aperture(std::uint32_t unit_h) {
        this->gp[eax] = unit_h;
        this->call(0x18f5cfu, 0x18f5d4u, 0x18f7a0u, step_aperture);
    }

    void call_dispatch_lipsync(std::uint16_t first_perm, std::uint32_t perm_idx, std::uint32_t perms,
                               std::uint32_t ptime_raw, std::uint32_t unit_h, std::uint32_t perm_shift) {
        const std::uint32_t fp = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(first_perm)));
        std::uint32_t d = this->flags.plus(fp, perm_idx, 4);
        this->push(0x18f5e5u, ptime_raw);
        d = this->flags.shift(d, perm_shift, 4);
        d = this->flags.plus(d, perms, 4);
        this->gp[edx] = d;
        this->push(0x18f5ebu, d);
        this->push(0x18f5ecu, this->gp[edi]);
        this->push(0x18f5edu, unit_h);
        this->call(0x18f5eeu, 0x18f5f3u, 0x18f810u, dispatch_lipsync);
    }

    void finish(bool pop_ebx_reg) {
        if (pop_ebx_reg) this->gp[ebx] = this->pop(0x18f5f3u);
        this->gp[esi] = this->pop(0x18f5f4u);
        this->gp[ebp] = this->pop(0x18f5f5u);
        this->ret(0x18f5f6u, logic::ret_pop_bytes);
        this->publish(0x18f5f6u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == tag_instances_read || a == sound_gestalt_check_read || a == pitch_ranges_ptr_read ||
            a == arg_playback_time_dispatch_read)
            this->gp[ecx] = value;
        else if (a == arg_perm_idx_read) this->gp[ebp] = value;
        else if (a == sound_def_read || a == sound_gestalt_update_read) this->gp[esi] = value;
        else if (a == class_flags_read) this->gp[eax] = (this->gp[eax] & ~0xffu) | (value & 0xffu);
        else if (a == extra_info_idx_read) this->gp[eax] = (this->gp[eax] & 0xffff0000u) | (value & 0xffffu);
        else if (a == extra_infos_ptr_read || a == local_sample_int_read ||
                 a == arg_unit_handle_aperture_read || a == arg_unit_handle_dispatch_read)
            this->gp[eax] = value;
        else if (a == first_pitch_range_read)
            this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == arg_pitch_range_idx_read) this->gp[edx] = value;
        else if (a == pr_first_perm_read)
            this->gp[edx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == perms_ptr_read) this->gp[ebx] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_speech_update_mouth_and_lipsync::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class ReadMouth, class StepAperture, class DispatchLipsync>
bool bridge(State &s, Reference reference, Route route,
            ReadMouth read_mouth, StepAperture step_aperture, DispatchLipsync dispatch_lipsync) {
    return run_owner(s, 0x18f510u, 0x18f5f6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, ReadMouth, StepAperture, DispatchLipsync>(
                v, c, t, route, read_mouth, step_aperture, dispatch_lipsync);
        });
}
} // namespace halo2::native_unit_speech_update_mouth_and_lipsync_detail
