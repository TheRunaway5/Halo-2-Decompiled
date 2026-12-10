#pragma once
// Boundary adapter for sound random short range evaluator, 127E00
// (native_tu15_sound_random_short_systems.hpp).
// ABI: EAX = sound_def_ptr, ECX = seed_ptr; returns interpolated value on ST(0).
// HALO2_REFERENCE_SOUND_RANDOM_SHORT=1 restores the translated body.
// HALO2_VERIFY_SOUND_RANDOM_SHORT=1 records the native run and replays the
// unmodified translated body against it.
#include "audio/native_tu15_sound_random_short_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include <bit>
#include <utility>

namespace halo2::native_sound_random_short_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_random_short;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::sound_random_short::Access;
using Outcome = logic::sound_random_short::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_RANDOM_SHORT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_RANDOM_SHORT"); return v; }
enum Branch : unsigned { sampled, signed_fixup, branch_count };
static_assert(unsigned(Outcome::signed_fixup) == Branch::signed_fixup);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound random short"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x127e01u, 0x127e05u, 0x127e0fu, 0x127e12u, 0x127e19u,
    0x127e1du, 0x127e21u, 0x127e25u, 0x127e29u, 0x127e2bu,
    0x127e3au, 0x127e41u, 0x127e45u, 0x127e4bu, 0x127e51u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::inv_65536_const) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void push_ecx() { this->push(0x127e00u, this->gp[ecx]); }
    void push_esi() { this->push(0x127e0eu, this->gp[esi]); }
    std::uint32_t scratch_slot_addr() const { return this->gp[esp] + 4u; }

    std::uint32_t scale_offset(std::uint32_t idx) {
        this->gp[eax] = this->flags.product(idx, logic::scale_entry_stride);
        return this->gp[eax];
    }

    std::uint32_t add_scales_base(std::uint32_t idx_off, std::uint32_t scales_base) {
        this->gp[eax] = this->flags.plus(idx_off, scales_base, 4);
        return this->gp[eax];
    }

    std::uint32_t advance_seed(std::uint32_t seed) {
        auto &gp = this->gp;
        gp[eax] = this->flags.product(seed, logic::lcg_multiplier);
        gp[eax] = this->flags.plus(gp[eax], logic::lcg_increment, 4);
        return gp[eax];
    }

    std::uint32_t extract_u16(std::uint32_t seed) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(seed, 0x10u, 4, false);
        this->flags.logic(gp[eax] & gp[eax], 4);
        return gp[eax];
    }

    void push_i32_x87(std::uint32_t bits) {
        this->s.fp.push(static_cast<long double>(std::bit_cast<std::int32_t>(bits)));
        this->s.fp.status &= ~0x200u;
    }

    bool needs_signed_fixup() const { return this->flags.sf != this->flags.of; }

    void add_x87_f32(std::uint32_t bits) {
        this->s.fp.st(0) = fp_math::add(this->s.fp.st(0), fp_math::ext(std::bit_cast<float>(bits)));
    }

    void mul_x87_f32(std::uint32_t bits) {
        this->s.fp.st(0) = fp_math::mul(this->s.fp.st(0), fp_math::ext(std::bit_cast<float>(bits)));
    }

    void finish_x87_and_epilogue() {
        auto &fp = this->s.fp;
        this->gp[esi] = this->pop(0x127e57u);
        std::swap(fp.st(0), fp.st(2));
        fp.status &= ~0x200u;
        fp.st(0) = fp_math::sub(fp.st(0), fp.st(1));
        fp.st(2) = fp_math::mul(fp.st(2), fp.st(0));
        fp.pop();
        std::swap(fp.st(0), fp.st(1));
        fp.status &= ~0x200u;
        fp.st(0) = fp_math::add(fp.st(0), fp.st(1));
        std::swap(fp.st(0), fp.st(1));
        fp.status &= ~0x200u;
        fp.status &= ~0x200u;
        fp.pop();
        this->gp[ecx] = this->pop(0x127e66u);
        this->ret(0x127e67u, 0u);
        this->publish(0x127e67u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case scale_index:
        case min_short_load:
            gp[eax] = logic::widen16(v);
            break;
        case sound_gestalt_ptr:
            gp[edx] = v;
            break;
        case scales_base_ptr:
            gp[esi] = v;
            break;
        case max_short_load:
            gp[edx] = logic::widen16(v);
            break;
        case seed_load:
            gp[eax] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_random_short::sample(memory, *this, this->gp[eax], this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference> bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x127e00u, 0x127e67u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_random_short_detail
