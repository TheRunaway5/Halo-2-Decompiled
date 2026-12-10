#pragma once
// Boundary adapter for sound permutation mouth-amplitude sample reader, 21F860
// (native_tu15_sound_perm_mouth_sample_read_systems.hpp).
// ABI: EAX = sound_tag_datum, DX = pitch_range_offset, CX = perm_index,
//      [ESP+4] = sample_index -> XMM0 = mouth_amplitude (RET 4).
// HALO2_REFERENCE_SOUND_PERM_MOUTH_SAMPLE_READ=1 restores the translated body.
// HALO2_VERIFY_SOUND_PERM_MOUTH_SAMPLE_READ=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_sound_perm_mouth_sample_read_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_sound_perm_mouth_sample_read_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_perm_mouth_sample_read;
using Access = logic::sound_perm_mouth_sample_read::Access;
using Outcome = logic::sound_perm_mouth_sample_read::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_PERM_MOUTH_SAMPLE_READ"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_PERM_MOUTH_SAMPLE_READ"); return v; }
enum Branch : unsigned {
    perm_out_of_range,
    empty_mouth_samples,
    negative_sample_clamped_zero,
    sample_clamped_max,
    sample_in_range,
    branch_count,
};
static_assert(unsigned(Outcome::sample_in_range) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound perm mouth sample read"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }

inline constexpr std::uint32_t sites[]{
    0x21f861u, // arg_sample_index_read
    0x21f871u, // tag_instances_read
    0x21f877u, // sound_def_read
    0x21f87bu, // first_pitch_range_read
    0x21f88au, // sound_gestalt_read
    0x21f890u, // pitch_ranges_ptr_read
    0x21f89cu, // perm_count_read
    0x21f8b2u, // extra_info_idx_read
    0x21f8b6u, // first_perm_read
    0x21f8bdu, // extra_infos_ptr_read
    0x21f8c0u, // perms_ptr_read
    0x21f8c3u, // extra_info_block_read
    0x21f8c9u, // chunks_ptr_read
    0x21f8cfu, // perm_chunk_idx_read
    0x21f8d7u, // sample_count_read
    0x21f8f4u, // data_base_ptr_read
    0x21f8f7u, // sample_offset_read
    0x21f8feu, // sample_byte_read
    0x21f908u, // byte_scale_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::byte_scale_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }

    void push_ebp() { this->push(0x21f860u, this->gp[ebp]); }
    void push_edi() { this->push(0x21f88fu, this->gp[edi]); }

    std::uint32_t prepare_tag_offset_save_esi(std::uint32_t mask, std::uint32_t shift) {
        std::uint32_t idx = this->flags.logic(this->gp[eax] & mask, 4);
        idx = this->flags.shift(idx, shift, 4);
        this->gp[eax] = idx;
        this->push(0x21f86du, this->gp[esi]);
        this->gp[esi] = (this->gp[esi] & 0xffff0000u) | (this->gp[ecx] & 0xffffu);
        return idx;
    }

    std::uint32_t add_pitch_range_and_test_perm(std::uint16_t first_pr) {
        const std::uint32_t a = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(first_pr)));
        const std::uint32_t d = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(this->gp[edx]))));
        this->gp[edx] = d;
        this->gp[eax] = this->flags.plus(a, d, 4);
        const std::uint16_t si_val = std::uint16_t(this->gp[esi] & 0xffffu);
        this->flags.logic(si_val & si_val, 2);
        this->gp[edx] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[edx];
    }

    std::uint32_t resolve_pr_ptr(std::uint32_t pr_base, std::uint32_t pr_scaled3) {
        this->gp[edx] = pr_base + pr_scaled3 * 4u;
        return this->gp[edx];
    }

    bool is_perm_negative() const { return this->flags.sf != this->flags.of; }

    void clamp_perm_zero() {
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
    }

    void clamp_perm_upper(std::uint16_t perm_cnt) {
        this->gp[edi] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(perm_cnt)));
        this->push(0x21f8a0u, this->gp[ebx]);
        this->gp[ebx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(this->gp[esi]))));
        this->gp[edi] = this->flags.increment(this->gp[edi], 4, true);
        this->flags.minus(this->gp[ebx], this->gp[edi], 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->gp[edi] = this->gp[ebx];
        }
        this->gp[ebx] = this->pop(0x21f8aau);
    }

    bool clamped_perm_matches() {
        this->gp[esi] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(this->gp[esi]))));
        this->flags.minus(this->gp[edi], this->gp[esi], 4);
        return this->flags.zf;
    }

    std::uint32_t scale_extra_info(std::uint16_t idx16, std::uint32_t stride) {
        const std::uint32_t idx = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(idx16)));
        this->gp[ecx] = this->flags.product(idx, stride);
        return this->gp[ecx];
    }

    std::uint32_t add_perm_index(std::uint16_t first_perm) {
        const std::uint32_t fp = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(first_perm)));
        this->gp[edx] = this->flags.plus(fp, this->gp[esi], 4);
        return this->gp[edx];
    }

    std::uint32_t shift_perm_index(std::uint32_t idx, std::uint32_t shift) {
        this->gp[edx] = this->flags.shift(idx, shift, 4);
        return this->gp[edx];
    }

    std::uint32_t shift_chunk_index(std::uint8_t idx8, std::uint32_t shift) {
        const std::uint32_t idx = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(idx8)));
        this->gp[eax] = this->flags.shift(idx, shift, 4);
        return this->gp[eax];
    }

    std::uint32_t finish_chunk_ptr_and_test_count(std::uint32_t chunks, std::uint32_t chunk_off, std::uint32_t count) {
        this->gp[eax] = this->flags.plus(chunk_off, chunks, 4);
        this->flags.logic(count & count, 4);
        return this->gp[eax];
    }

    bool is_positive_dword() const { return !this->flags.zf && (this->flags.sf == this->flags.of); }

    bool is_sample_arg_negative(std::uint32_t sample_arg) {
        const std::uint16_t bp_val = std::uint16_t(sample_arg & 0xffffu);
        this->flags.logic(bp_val & bp_val, 2);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t clamp_sample_zero() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        return this->gp[ecx];
    }

    bool clamp_sample_upper(std::uint32_t sample_arg, std::uint32_t count, std::uint32_t &out_clamped) {
        this->gp[edx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(sample_arg))));
        this->gp[ecx] = this->flags.increment(count, 4, true);
        this->flags.minus(this->gp[edx], this->gp[ecx], 4);
        const bool clamped = !this->flags.zf && (this->flags.sf == this->flags.of);
        if (!clamped) {
            this->gp[ecx] = this->gp[edx];
        }
        out_clamped = this->gp[ecx];
        return clamped;
    }

    std::uint32_t compute_sample_addr(std::uint32_t data_base, std::uint32_t sample_off, std::uint32_t clamped) {
        this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(clamped))));
        this->gp[edx] = this->flags.plus(data_base, this->gp[ecx], 4);
        return this->gp[edx] + sample_off;
    }

    void pop_edi_esi_and_convert(std::uint8_t raw_byte) {
        this->gp[edi] = this->pop(0x21f902u);
        this->gp[esi] = this->pop(0x21f903u);
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], std::int32_t(std::uint32_t(raw_byte)));
    }

    void scale_and_finish(std::uint32_t scale_bits) {
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], scalar(scale_bits));
        this->gp[ebp] = this->pop(0x21f910u);
        this->ret(0x21f911u, logic::ret_pop_bytes);
        this->publish(0x21f911u);
    }

    void finish_zero() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->gp[edi] = this->pop(0x21f917u);
        this->gp[esi] = this->pop(0x21f918u);
        this->gp[ebp] = this->pop(0x21f919u);
        this->ret(0x21f91au, logic::ret_pop_bytes);
        this->publish(0x21f91au);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arg_sample_index_read) this->gp[ebp] = value;
        else if (a == tag_instances_read || a == sound_def_read || a == sample_count_read) this->gp[ecx] = value;
        else if (a == sample_byte_read) this->gp[ecx] = value & 0xffu;
        else if (a == first_pitch_range_read)
            this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == sound_gestalt_read || a == perms_ptr_read || a == sample_offset_read) this->gp[eax] = value;
        else if (a == pitch_ranges_ptr_read || a == extra_infos_ptr_read || a == extra_info_block_read) this->gp[edi] = value;
        else if (a == perm_count_read)
            this->gp[edi] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == extra_info_idx_read)
            this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == first_perm_read)
            this->gp[edx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == chunks_ptr_read) this->gp[esi] = value;
        else if (a == perm_chunk_idx_read)
            this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(value))));
        else if (a == data_base_ptr_read) this->gp[edx] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_perm_mouth_sample_read::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x21f860u, 0x21f91au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_perm_mouth_sample_read_detail
