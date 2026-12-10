#pragma once
// Boundary adapter for unit observer view reset entrypoint, 158690
// (native_tu15_unit_view_reset_systems.hpp).
// ABI: EAX = unit_datum -> void (RET 0).
// Direct calls: run_bcdf0 (x2), run_246cf0.
// HALO2_REFERENCE_UNIT_VIEW_RESET=1 restores the translated body.
// HALO2_VERIFY_UNIT_VIEW_RESET=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/units/native_tu15_unit_view_reset_systems.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_unit_view_reset_detail {
using native_object_tick_detail::Trace;
using native_object_tick_detail::sx16;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_unit_view_reset;
using Access = logic::unit_view_reset::Access;
using Outcome = logic::unit_view_reset::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_VIEW_RESET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_VIEW_RESET"); return v; }
enum Branch : unsigned {
    unit_not_found,
    unit_no_player,
    player_not_local,
    reset_no_scenario,
    reset_default_speed,
    reset_with_speed_override,
    branch_count,
};
static_assert(unsigned(Outcome::reset_with_speed_override) == Branch::reset_with_speed_override);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit view reset"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x1586a2u, 0x1586c1u, 0x1586c7u, 0x1586ccu, 0x1586dbu, 0x1586ffu,
    0x158707u, 0x15870eu, 0x158713u, 0x15871bu, 0x158725u, 0x15872du,
    0x158737u, 0x15873cu, 0x15876au, 0x15876fu, 0x15877cu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::obs_speed_write) + 1u);

template<class State, class LookupChild, class ResetChild>
struct Adapter : Port<State> {
    LookupChild &lookup_child;
    ResetChild &reset_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, LookupChild &lc, ResetChild &rc)
        : Port<State>(s, c, t, {}), lookup_child(lc), reset_child(rc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t xmm0_bits() const { return bits(this->s.xmm[0]); }

    std::uint32_t prologue_and_lookup_unit_1(std::uint32_t unit_datum) {
        auto &gp = this->gp;
        this->push(0x158690u, gp[esi]);
        this->push(0x158691u, logic::unit_type_mask);
        gp[esi] = unit_datum;
        this->call(0x158695u, 0x15869au, logic::object_lookup_target, lookup_child);
        return gp[eax];
    }

    bool test_nonnull(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    bool is_valid_datum(std::uint32_t d) {
        this->flags.minus(d, logic::invalid_datum, 4);
        return !this->flags.zf;
    }

    std::uint32_t lookup_unit_2(std::uint32_t unit_datum) {
        this->push(0x1586b1u, logic::unit_type_mask);
        this->gp[eax] = unit_datum;
        this->call(0x1586b5u, 0x1586bau, logic::object_lookup_target, lookup_child);
        return this->gp[eax];
    }

    bool set_ecx_neg1_and_test_nonnull(std::uint32_t ptr) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | logic::invalid_datum, 4);
        this->flags.logic(ptr & ptr, 4);
        return !this->flags.zf;
    }

    std::uint32_t scale_player_datum(std::uint32_t p) {
        this->gp[ecx] = this->flags.logic(p & 0xffffu, 4);
        this->gp[ecx] = this->flags.product(this->gp[ecx], logic::player_record_stride);
        return this->gp[ecx];
    }

    std::uint32_t sign_extend_user_idx(std::uint32_t raw) {
        this->gp[edx] = sx16(raw);
        return this->gp[edx];
    }

    std::uint32_t compute_observer_slot_and_call_reset(std::uint32_t user_idx) {
        auto &gp = this->gp;
        gp[esi] = user_idx + user_idx * 4u;
        this->push(0x1586ecu, gp[edi]);
        gp[esi] = this->flags.shift(gp[esi], 6u, 4);
        gp[edi] = logic::observer_table_base + gp[esi];
        this->push(0x1586f6u, logic::invalid_datum);
        gp[eax] = gp[edi];
        this->call(0x1586fau, 0x1586ffu, logic::observer_reset_target, reset_child);
        return gp[esi];
    }

    void pop_edi() { this->gp[edi] = this->pop(0x158734u); }

    void eval_callback_constant_checks() {
        auto &gp = this->gp;
        gp[ecx] = logic::observer_callback_fn;
        this->flags.minus(gp[ecx], 0x245ea0u, 4);
        gp[edx] = logic::observer_callback_fn;
        this->flags.minus(gp[edx], 0x245400u, 4);
    }

    bool speed_differs_from_zero(std::uint32_t z_bits) {
        this->flags.scalar_compare(this->s.xmm[0], scalar(z_bits), true);
        const std::uint32_t ah = (this->flags.bits() | 2u) & 0xffu;
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (ah << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return this->flags.pf;
    }

    void finish() {
        this->gp[esi] = this->pop(0x158784u);
        this->ret(0x158785u, 0u);
        this->publish(0x158785u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == unit_player_check_read || a == players_array_read || a == scenario_active_read ||
            a == scenario_globals_read || a == scenario_observer_ptr_read) this->gp[eax] = v;
        else if (a == unit_player_fetch_read) this->gp[ecx] = v;
        else if (a == players_data_read) this->gp[edx] = v;
        else if (a == switch_timer_read || a == unit_one_read || a == scenario_speed_read) this->s.xmm[0] = scalar(v);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_view_reset::run(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class LookupChild, class ResetChild>
bool bridge(State &s, Reference reference, LookupChild lookup_child, ResetChild reset_child) {
    return run_owner(s, 0x158690u, 0x158785u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, LookupChild, ResetChild>(v, c, t, lookup_child, reset_child);
        });
}
} // namespace halo2::native_unit_view_reset_detail
