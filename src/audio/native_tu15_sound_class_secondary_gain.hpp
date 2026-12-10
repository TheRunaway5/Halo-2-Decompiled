#pragma once
// Boundary adapter for sound class secondary gain query, 21F7F0
// (native_tu15_sound_class_secondary_gain_systems.hpp).
// ABI: EDX = SoundDef* -> EAX = float bits (and XMM0) (RET 0).
// HALO2_REFERENCE_SOUND_CLASS_SECONDARY_GAIN=1 restores the translated body.
// HALO2_VERIFY_SOUND_CLASS_SECONDARY_GAIN=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_class_secondary_gain_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_sound_class_secondary_gain_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_sound_class_secondary_gain;
using Access = logic::sound_class_secondary_gain::Access;
using Outcome = logic::sound_class_secondary_gain::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CLASS_SECONDARY_GAIN"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CLASS_SECONDARY_GAIN"); return v; }
enum Branch : unsigned { resolved_from_globals, resolved_null_globals, branch_count };
static_assert(unsigned(Outcome::resolved_null_globals) == Branch::resolved_null_globals);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound class secondary gain"}; return v; }

inline std::uint32_t widen8(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int8_t>(raw & 0xffu)));
}
inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x21f7f0u, 0x21f7f5u, 0x21f802u, 0x21f80cu, 0x21f80fu, 0x21f81du,
    0x21f821u, 0x21f825u, 0x21f82bu, 0x21f82fu, 0x21f836u, 0x21f83bu,
    0x21f83eu, 0x21f842u, 0x21f846u, 0x21f84cu, 0x21f84fu, 0x21f854u,
    0x21f859u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_sum_ret_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    void sub_stack() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
    }

    bool test_nonzero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    std::uint32_t zero_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        return this->gp[eax];
    }

    std::uint32_t compute_tag_off(std::uint32_t tag) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(tag & 0xffffu, 4);
        gp[eax] = this->flags.shift(gp[eax], 4u, 4);
        return gp[eax];
    }

    std::uint32_t mul_class_stride(std::uint32_t key) {
        this->gp[ecx] = this->flags.product(widen8(key), logic::sound_class_stride);
        return this->gp[ecx];
    }

    std::uint32_t compute_mix_idx5(std::uint32_t key) {
        const std::uint32_t s8 = widen8(key);
        this->gp[edx] = s8 + s8 * 4u;
        return this->gp[edx];
    }

    std::uint32_t add_gains(std::uint32_t lhs, std::uint32_t rhs) {
        this->s.xmm[0] = ordered_add_ss(scalar(lhs), scalar(rhs));
        return scalar_bits(this->s.xmm[0]);
    }

    void finish() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x21f85fu, 0u);
        this->publish(0x21f85fu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case scenario_ptr_read:
        case globals_data_read:
        case classes_tag_read:
        case classes_def_read:
        case classes_data_read:
        case mix_globals_read:
        case mix_entries_read:
        case local_sum_ret_read:
            gp[eax] = v;
            break;
        case globals_count_read:
        case tag_instances_read:
        case class_gain_read:
            gp[ecx] = v;
            break;
        case sound_class_key_read:
            gp[ecx] = widen8(v);
            break;
        case mix_group_key_read:
            gp[eax] = widen8(v);
            break;
        case mix_gain_read:
            gp[edx] = v;
            break;
        case local_mix_sse_read:
            this->s.xmm[0] = scalar(v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_class_secondary_gain::run(memory, *this, this->gp[edx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x21f7f0u, 0x21f85fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_class_secondary_gain_detail
