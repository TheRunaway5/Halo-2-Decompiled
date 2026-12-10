#pragma once
// Boundary adapter for AI prop distance sign test, 2753C0
// (native_tu15_ai_prop_distance_sign_test_systems.hpp).
// ABI: [ESP+0xC] = input_ptr -> EAX = 1 or AX = 0xFFFF (RET 12).
// HALO2_REFERENCE_AI_PROP_DISTANCE_SIGN_TEST=1 restores the translated body.
// HALO2_VERIFY_AI_PROP_DISTANCE_SIGN_TEST=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_ai_prop_distance_sign_test_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstddef>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_ai_prop_distance_sign_test_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ai_prop_distance_sign_test;
using Access = logic::ai_prop_distance_sign_test::Access;
using Outcome = logic::ai_prop_distance_sign_test::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_PROP_DISTANCE_SIGN_TEST"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_PROP_DISTANCE_SIGN_TEST"); return v; }
enum Branch : unsigned { positive, negative, branch_count };
static_assert(unsigned(Outcome::negative) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI prop distance sign test"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2753c0u, // arg_input_ptr_read
    0x2753c4u, // input_distance_read
    0x2753ccu, // threshold_read
};

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t arg_input_ptr_address() const { return this->gp[esp] + 0x0cu; }

    void set_negative_sentinel(std::uint32_t sentinel) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | sentinel, 4);
    }

    bool compare_and_test_parity(std::uint32_t threshold_bits, std::uint32_t mask) {
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(threshold_bits)), true);
        const std::uint8_t ah = static_cast<std::uint8_t>((this->flags.bits() | 2u) & 0xffu);
        this->gp[eax] = (this->gp[eax] & 0xffff00ffu) | (static_cast<std::uint32_t>(ah) << 8u);
        this->flags.logic(ah & mask, 1);
        return this->flags.pf;
    }

    void finish_positive(std::uint32_t val) {
        this->gp[eax] = val;
        this->ret(0x2753deu, 12u);
        this->publish(0x2753deu);
    }

    void finish_negative() {
        this->gp[eax] = (this->gp[eax] & 0xffff0000u) | (this->gp[ecx] & 0xffffu);
        this->ret(0x2753e4u, 12u);
        this->publish(0x2753e4u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arg_input_ptr_read) this->gp[eax] = value;
        else if (a == input_distance_read) this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(value));
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ai_prop_distance_sign_test::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x2753c0u, 0x2753e4u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ai_prop_distance_sign_test_detail
