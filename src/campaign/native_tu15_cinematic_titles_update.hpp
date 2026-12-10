#pragma once
// Boundary adapter for cinematic globals and chapter titles update, 13F160
// (native_tu15_cinematic_titles_update_systems.hpp).
// ABI: void(void) (RET 0).
// HALO2_REFERENCE_CINEMATIC_TITLES_UPDATE=1 restores the translated body.
// HALO2_VERIFY_CINEMATIC_TITLES_UPDATE=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_cinematic_titles_update_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_cinematic_titles_update_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_cinematic_titles_update;
using Access = logic::cinematic_titles_update::Access;
using Outcome = logic::cinematic_titles_update::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CINEMATIC_TITLES_UPDATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CINEMATIC_TITLES_UPDATE"); return v; }
enum Branch : unsigned {
    null_cinematic_globals,
    countdown_expired,
    letterbox_fade_in_clamped,
    letterbox_fade_in_partial,
    letterbox_fade_out_clamped,
    letterbox_fade_out_partial,
    title_expired,
    title_continuing,
    idle_slots,
    branch_count,
};
static_assert(unsigned(Outcome::idle_slots) == Branch::idle_slots);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Cinematic titles update"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x13f160u, 0x13f165u, 0x13f16eu, 0x13f176u, 0x13f17bu, 0x13f183u,
    0x13f18cu, 0x13f18fu, 0x13f19au, 0x13f1a2u, 0x13f1aau, 0x13f1b7u,
    0x13f1bcu, 0x13f1c0u, 0x13f1cbu, 0x13f1d3u, 0x13f1d7u, 0x13f1dfu,
    0x13f1e8u, 0x13f1f4u, 0x13f200u, 0x13f21au, 0x13f220u, 0x13f220u,
    0x13f224u, 0x13f22au, 0x13f233u, 0x13f23bu, 0x13f245u, 0x13f24au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot_elapsed_clear_write) + 1u);

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline __m128 ordered_add_ss(__m128 lhs, __m128 rhs) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm("addss %1, %0" : "+x"(lhs) : "x"(rhs));
    return lhs;
#else
    return _mm_add_ss(lhs, rhs);
#endif
}

inline __m128 ordered_mul_ss(__m128 lhs, __m128 rhs) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm("mulss %1, %0" : "+x"(lhs) : "x"(rhs));
    return lhs;
#else
    return _mm_mul_ss(lhs, rhs);
#endif
}

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    bool test_countdown_and_setup(std::uint32_t cd_active) {
        this->flags.logic(cd_active & cd_active, 4);
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        this->push(0x13f16du, this->gp[ebx]);
        return !this->flags.zf;
    }

    std::uint32_t sub_countdown(std::uint32_t rem_bits, std::uint32_t dt_bits) {
        this->s.xmm[0] = _mm_sub_ss(scalar(rem_bits), scalar(dt_bits));
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return bits(this->s.xmm[0]);
    }

    bool countdown_done() const { return !this->flags.cf; }

    void zero_ecx() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
    }

    bool test_cin_nonnull(std::uint32_t cin) {
        this->flags.logic(cin & cin, 4);
        return !this->flags.zf;
    }

    void finish_null() {
        this->gp[ebx] = this->pop(0x13f259u);
        this->ret(0x13f25au, 0u);
        this->publish(0x13f25au);
    }

    bool test_showing_and_save(std::uint32_t showing) {
        this->flags.logic((showing & 0xffu) & (showing & 0xffu), 1);
        this->push(0x13f19fu, this->gp[ebp]);
        this->push(0x13f1a0u, this->gp[esi]);
        this->push(0x13f1a1u, this->gp[edi]);
        return !this->flags.zf;
    }

    bool letterbox_positive(std::uint32_t lb_bits) {
        this->s.xmm[0] = scalar(lb_bits);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        return !(this->flags.cf || this->flags.zf);
    }

    bool retest_showing(std::uint32_t showing) {
        this->flags.logic((showing & 0xffu) & (showing & 0xffu), 1);
        return !this->flags.zf;
    }

    std::uint32_t add_and_cmp_one(std::uint32_t dt_bits, std::uint32_t cur_bits, std::uint32_t one_bits) {
        this->s.xmm[0] = ordered_add_ss(scalar(dt_bits), scalar(cur_bits));
        this->s.xmm[1] = scalar(one_bits);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        return bits(this->s.xmm[0]);
    }

    bool exceeds_one() const { return !(this->flags.cf || this->flags.zf); }

    std::uint32_t sub_and_cmp_zero(std::uint32_t cur_bits, std::uint32_t dt_bits) {
        this->s.xmm[0] = _mm_sub_ss(scalar(cur_bits), scalar(dt_bits));
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        return bits(this->s.xmm[0]);
    }

    bool at_or_below_zero() const { return this->flags.cf || this->flags.zf; }

    std::uint32_t clamp_to_xmm1() {
        this->s.xmm[0] = this->s.xmm[1];
        return bits(this->s.xmm[0]);
    }

    std::uint32_t begin_title_loop(std::uint32_t cin) {
        this->gp[eax] = this->flags.plus(cin, 8u, 4);
        this->gp[ebp] = logic::title_slot_count;
        return this->gp[eax];
    }

    bool is_negative_title(std::uint32_t raw_title) {
        const std::uint32_t w = raw_title & 0xffffu;
        this->flags.logic(w & w, 2);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t zero_edx() {
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        return this->gp[edx];
    }

    std::uint32_t clamp_upper(std::uint32_t raw_title, std::uint32_t count) {
        auto &gp = this->gp;
        gp[edx] = logic::widen16(raw_title);
        gp[ecx] = this->flags.increment(count, 4, true);
        this->flags.minus(gp[edx], gp[ecx], 4);
        if (!(this->flags.zf || (this->flags.sf != this->flags.of))) {
            gp[edx] = gp[ecx];
        }
        return gp[edx];
    }

    bool title_index_valid(std::uint32_t clamped, std::uint32_t raw_title) {
        this->gp[ecx] = logic::widen16(raw_title);
        this->flags.minus(clamped, this->gp[ecx], 4);
        return this->flags.zf;
    }

    std::uint32_t compute_title_idx9(std::uint32_t signed_idx) {
        this->gp[edx] = signed_idx + signed_idx * 8u;
        return this->gp[edx];
    }

    std::uint32_t inc_word(std::uint32_t cur) {
        return this->flags.increment(cur & 0xffffu, 2, false);
    }

    void sum_title_duration(std::uint32_t fade_out_bits, std::uint32_t up_time_bits, std::uint32_t def_base) {
        this->s.xmm[1] = ordered_add_ss(scalar(fade_out_bits), scalar(up_time_bits));
        this->gp[ecx] = def_base;
    }

    bool title_time_elapsed(std::uint32_t elapsed_ticks, std::uint32_t dt_bits) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(elapsed_ticks));
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], scalar(dt_bits));
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        return !this->flags.cf;
    }

    bool advance_slot(std::uint32_t &slot_ptr) {
        this->gp[eax] = this->flags.plus(slot_ptr, sizeof(logic::CinematicTitleSlotLayout), 4);
        slot_ptr = this->gp[eax];
        this->gp[ebp] = this->flags.increment(this->gp[ebp], 4, true);
        return !this->flags.zf;
    }

    void finish_full() {
        this->gp[edi] = this->pop(0x13f256u);
        this->gp[esi] = this->pop(0x13f257u);
        this->gp[ebp] = this->pop(0x13f258u);
        this->gp[ebx] = this->pop(0x13f259u);
        this->ret(0x13f25au, 0u);
        this->publish(0x13f25au);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case cinematic_globals_ptr:
            gp[eax] = v;
            break;
        case countdown_active_read:
        case chapter_count_read:
        case chapter_data_read:
            gp[ecx] = v;
            break;
        case game_time_globals_ptr:
            gp[ebx] = v;
            break;
        case letterbox_showing_read:
            set_low_byte(gp[ecx], v);
            break;
        case scenario_ptr_read:
            gp[edi] = v;
            break;
        case slot_title_read:
            gp[esi] = (gp[esi] & 0xffff0000u) | (v & 0xffffu);
            break;
        case slot_elapsed_reload:
            gp[edx] = logic::widen16(v);
            break;
        case countdown_remaining_read:
        case letterbox_check_read:
        case fade_in_dt_read:
        case fade_out_amount_read:
            this->s.xmm[0] = scalar(v);
            break;
        case unit_one_read:
        case title_fade_out_read:
            this->s.xmm[1] = scalar(v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::cinematic_titles_update::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x13f160u, 0x13f25au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_cinematic_titles_update_detail
