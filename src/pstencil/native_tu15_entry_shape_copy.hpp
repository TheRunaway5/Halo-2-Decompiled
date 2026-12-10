#pragma once
// Boundary adapter for entry shape copy, C39B0
// (native_tu15_entry_shape_copy_systems.hpp).
// ABI: ESI = light entry, EDX = shape record, EBX = light scale state; EDI saved.
// HALO2_REFERENCE_ENTRY_SHAPE_COPY=1 restores the translated body.
// HALO2_VERIFY_ENTRY_SHAPE_COPY=1 records the native run and replays the
// unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "pstencil/native_tu15_entry_shape_copy_systems.hpp"
#include <cstring>

namespace halo2::native_entry_shape_copy_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_entry_shape_copy;
using Access = logic::entry_shape_copy::Access;
using Outcome = logic::entry_shape_copy::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_ENTRY_SHAPE_COPY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_ENTRY_SHAPE_COPY"); return v; }
enum Branch : unsigned { simple_unscaled, simple_scaled, shaped, branch_count };
static_assert(unsigned(Outcome::shaped) == Branch::shaped);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Entry shape copy"}; return v; }

inline __m128 lane0(std::uint32_t bits) {
    float value{};
    std::memcpy(&value, &bits, sizeof(value));
    return _mm_set_ss(value);
}
inline std::uint32_t low_bits(__m128 reg) {
    const float value = _mm_cvtss_f32(reg);
    std::uint32_t bits{};
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

template<class State> struct Adapter : Port<State> {
    unsigned words{};
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) {
        using enum Access;
        switch (a) {
        case clear: return 0xc39bau;
        case kind: return 0xc39bcu;
        case kind_store: return 0xc39c3u;
        case simple_primary: return 0xc39c8u;
        case simple_primary_store: return 0xc39cbu;
        case simple_secondary: return 0xc39ceu;
        case simple_secondary_store: return 0xc39d3u;
        case current_scale: return 0xc39d8u;
        case neutral_scale: return 0xc39ddu;
        case base_scale: return 0xc39eau;
        case scaled_secondary_store: return 0xc39f3u;
        case shape_read: {
            static constexpr std::uint32_t at[]{0xc39f9u, 0xc39ffu, 0xc3a05u, 0xc3a0bu, 0xc3a11u};
            return at[words];
        }
        case shape_write: {
            static constexpr std::uint32_t at[]{0xc39fcu, 0xc3a02u, 0xc3a08u, 0xc3a0eu, 0xc3a14u};
            return at[words];
        }
        }
        return 0u;
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        auto &fl = this->flags;
        auto &x = this->s.xmm;
        using enum Access;
        switch (a) {
        case kind:
            gp[eax] = logic::widen16(v);
            fl.logic(v & 0xffffu, 2);
            break;
        case simple_primary:
            gp[ecx] = v;
            break;
        case simple_secondary:
            x[0] = lane0(v);
            break;
        case current_scale:
            x[1] = lane0(v);
            break;
        case neutral_scale: {
            fl.scalar_compare(x[1], lane0(v), true);
            const std::uint32_t ah = (fl.bits() | 2u) & 0xffu;
            gp[eax] = (gp[eax] & ~0xff00u) | (ah << 8);
            fl.logic(ah & 0x44u, 1);
            break;
        }
        case base_scale:
            x[1] = _mm_div_ss(x[1], lane0(v));
            x[1] = ordered_mul_ss(x[1], x[0]);
            break;
        case shape_read:
            gp[(words & 1u) ? ecx : eax] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access a, std::uint32_t, std::uint32_t) {
        auto &gp = this->gp;
        if (a == Access::clear) {
            gp[edi] += step();
            --gp[ecx];
        }
        if (a == Access::shape_write) {
            ++words;
        }
    }

    std::uint32_t step() const { return (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u; }

    void clear_started() {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(0u, 4);
        gp[ecx] = logic::record_words;
        gp[edi] = gp[edx];
    }

    void pop_edi() { this->gp[edi] = this->pop(0xc39c5u); }

    bool scale_differs() const { return this->flags.pf != 0; }

    std::uint32_t scaled_secondary() const { return low_bits(this->s.xmm[1]); }

    void run() {
        auto &gp = this->gp;
        this->push(0xc39b0u, gp[edi]);
        Memory<Adapter> memory{*this};
        const auto outcome = logic::entry_shape_copy::copy(memory, *this, gp[esi], gp[edx], gp[ebx]);
        this->reached(unsigned(outcome));
        const std::uint32_t exit = (outcome == Outcome::simple_scaled) ? 0xc39f8u : 0xc3a17u;
        this->ret(exit, 0u);
        this->publish(exit);
    }
};

template<class State, class Reference> bool bridge(State &s, Reference reference) {
    return run_owner(s, 0xc39b0u, 0xc3a17u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_entry_shape_copy_detail
