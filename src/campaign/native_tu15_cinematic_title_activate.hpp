#pragma once
// Boundary adapter for cinematic title slot activation, 13ECC0
// (native_tu15_cinematic_title_activate_systems.hpp).
// ABI: stdcall(int16 title_index, float delay_seconds) (RET 8).
// Uses x87 FLD + FISTP with caller-supplied integer_spill.
// HALO2_REFERENCE_CINEMATIC_TITLE_ACTIVATE=1 restores the translated body.
// HALO2_VERIFY_CINEMATIC_TITLE_ACTIVATE=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_cinematic_title_activate_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_cinematic_title_activate_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_cinematic_title_activate;
using Access = logic::cinematic_title_activate::Access;
using Outcome = logic::cinematic_title_activate::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CINEMATIC_TITLE_ACTIVATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CINEMATIC_TITLE_ACTIVATE"); return v; }
enum Branch : unsigned { slots_full, activated_slot, branch_count };
static_assert(unsigned(Outcome::activated_slot) == Branch::activated_slot);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Cinematic title activate"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x13ecc0u, 0x13ecd3u, 0x13ecebu, 0x13ecf3u, 0x13ecf8u, 0x13ecfeu,
    0x13ed06u, 0x13ed0cu, 0x13ed12u, 0x13ed16u, 0x13ed1au, 0x13ed20u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot_elapsed_write) + 1u);

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline __m128 ordered_mul_ss(__m128 lhs, __m128 rhs) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm("mulss %1, %0" : "+x"(lhs) : "x"(rhs));
    return lhs;
#else
    return _mm_mul_ss(lhs, rhs);
#endif
}

template<class State, class Spill> struct Adapter : Port<State> {
    Spill &spill;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Spill &sp)
        : Port<State>(s, c, t, {}), spill(sp) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void setup_scan() {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        gp[edx] = this->flags.logic(gp[edx] | logic::empty_title_dword, 4);
        this->push(0x13eccbu, gp[esi]);
    }

    std::uint32_t widen_slot_index(std::uint32_t idx) {
        this->gp[esi] = logic::widen16(idx);
        return this->gp[esi];
    }

    bool is_empty_slot(std::uint32_t cur_title) {
        this->flags.minus(cur_title & 0xffffu, this->gp[edx] & 0xffffu, 2);
        return this->flags.zf;
    }

    std::uint32_t inc_slot_index(std::uint32_t idx) {
        this->gp[eax] = this->flags.increment(idx, 4, false);
        return this->gp[eax];
    }

    bool more_slots(std::uint32_t idx) {
        this->flags.minus(idx & 0xffffu, logic::title_slot_count, 2);
        return this->flags.sf != this->flags.of;
    }

    void finish_full() {
        this->gp[esi] = this->pop(0x13ece1u);
        this->ret(0x13ece2u, 8u);
        this->publish(0x13ece2u);
    }

    bool check_found_slot_in_range(std::uint32_t idx) {
        this->flags.minus(idx & 0xffffu, logic::title_slot_count, 2);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t title_arg_addr() const { return this->gp[esp] + 0x08u; }
    std::uint32_t delay_arg_addr() const { return this->gp[esp] + 0x0cu; }

    std::uint32_t commit_slot_index(std::uint32_t idx) {
        this->gp[eax] = logic::widen16(idx);
        return this->gp[eax];
    }

    void convert_ticks_per_second(std::uint32_t tps) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(tps));
    }

    std::uint32_t multiply_delay(std::uint32_t delay_bits) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], scalar(delay_bits));
        return bits(this->s.xmm[0]);
    }

    std::uint32_t x87_round_to_int32(std::uint32_t float_bits) {
        auto &fp = this->s.fp;
        this->at(0x13ed12u);
        fp.push(static_cast<long double>(std::bit_cast<float>(float_bits)));
        fp.status &= ~0x200u;
        this->at(0x13ed16u);
        const std::uint32_t result = spill(fp.st(0), fp.status);
        fp.pop();
        return result;
    }

    std::uint32_t negate_ticks(std::uint32_t ticks) {
        this->gp[edx] = this->flags.minus(0u, ticks, 4);
        return this->gp[edx];
    }

    void finish_activated() {
        this->gp[esi] = this->pop(0x13ed25u);
        this->ret(0x13ed26u, 8u);
        this->publish(0x13ed26u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case cinematic_globals_ptr:
            gp[ecx] = v;
            break;
        case title_index_arg:
            gp[edx] = (gp[edx] & 0xffff0000u) | (v & 0xffffu);
            break;
        case game_time_globals_ptr:
        case delay_ticks_spill_read:
            gp[edx] = v;
            break;
        case ticks_per_second_read:
            gp[edx] = logic::widen16(v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::cinematic_title_activate::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Spill>
bool bridge(State &s, Reference reference, Spill spill) {
    return run_owner(s, 0x13ecc0u, 0x13ed26u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Spill>(v, c, t, spill); });
}
} // namespace halo2::native_cinematic_title_activate_detail
