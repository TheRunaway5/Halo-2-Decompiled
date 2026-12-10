#pragma once
// Boundary adapter for observer teammate existence check, 246E90
// (native_tu15_observer_has_teammate_systems.hpp).
// ABI: stdcall (uint32_t player_datum) -> AL = 1/0 (RET 4).
// HALO2_REFERENCE_OBSERVER_HAS_TEAMMATE=1 restores the translated body.
// HALO2_VERIFY_OBSERVER_HAS_TEAMMATE=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/units/native_tu15_observer_has_teammate_systems.hpp"

namespace halo2::native_observer_has_teammate_detail {
using native_object_tick_detail::Trace;
using native_object_tick_detail::sx8;
using native_object_tick_detail::sx16;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_observer_has_teammate;
using Access = logic::observer_has_teammate::Access;
using Outcome = logic::observer_has_teammate::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBSERVER_HAS_TEAMMATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBSERVER_HAS_TEAMMATE"); return v; }
enum Branch : unsigned {
    teammate_found,
    no_teammate_empty,
    no_teammate_exhausted,
    branch_count,
};
static_assert(unsigned(Outcome::no_teammate_exhausted) == Branch::no_teammate_exhausted);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Observer has teammate"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x246e92u, 0x246ea5u, 0x246eabu, 0x246eaeu, 0x246eb6u, 0x246ec3u,
    0x246ecau, 0x246ee1u, 0x246ef9u, 0x246efcu, 0x246f04u, 0x246f10u,
    0x246f17u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_team_cmp_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    void prologue_push_ebx_ebp() {
        this->push(0x246e90u, this->gp[ebx]);
        this->push(0x246e91u, this->gp[ebp]);
    }

    std::uint32_t scale_self_datum_and_push_esi_edi(std::uint32_t self_datum) {
        auto &gp = this->gp;
        gp[eax] = self_datum;
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = this->flags.product(gp[eax], logic::player_record_stride);
        this->push(0x246ea3u, gp[esi]);
        this->push(0x246ea4u, gp[edi]);
        return gp[eax];
    }

    std::uint32_t sign_extend_team_and_store_init(std::uint32_t raw) {
        this->gp[edx] = sx8(raw);
        return this->gp[edx];
    }

    void init_index_neg1() {
        this->gp[edx] = this->flags.logic(this->gp[edx] | logic::invalid_datum, 4);
    }

    bool inc_index_nonnegative() {
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, false);
        return !this->flags.sf;
    }

    bool index_below_high(std::uint32_t high) {
        this->flags.minus(this->gp[edx], high, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t prepare_bitmap_probe(std::uint32_t bmp) {
        auto &gp = this->gp;
        gp[ecx] = gp[edx];
        gp[ecx] = this->flags.logic(gp[ecx] & 0x1fu, 4);
        gp[eax] = 1u;
        gp[eax] = this->flags.shift(gp[eax], gp[ecx] & 0xffu, 4);
        gp[ecx] = gp[edx];
        gp[ecx] = this->flags.right(gp[ecx], 5u, 4, true);
        return bmp + gp[ecx] * 4u;
    }

    bool bitmap_bit_set(std::uint32_t word) {
        this->flags.logic(word & this->gp[eax], 4);
        return !this->flags.zf;
    }

    bool advance_inner_index(std::uint32_t high) {
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, false);
        this->flags.minus(this->gp[edx], high, 4);
        return this->flags.sf != this->flags.of;
    }

    bool index_is_invalid() {
        this->flags.minus(this->gp[edx], logic::invalid_datum, 4);
        return this->flags.zf;
    }

    std::uint32_t compute_entry_ptr(std::uint32_t dsize, std::uint32_t data) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.product(dsize, gp[edx]);
        gp[ecx] = this->flags.plus(gp[ecx], data, 4);
        return gp[ecx];
    }

    bool is_same_player(std::uint32_t salt, std::uint32_t self_datum) {
        auto &gp = this->gp;
        gp[esi] = sx16(salt);
        gp[esi] = this->flags.shift(gp[esi], 0x10u, 4);
        gp[esi] = this->flags.logic(gp[esi] | gp[edx], 4);
        this->flags.minus(gp[esi], self_datum, 4);
        return this->flags.zf;
    }

    bool team_matches(std::uint32_t cand_raw, std::uint32_t saved_team) {
        this->gp[eax] = sx8(cand_raw);
        this->flags.minus(this->gp[eax], saved_team, 4);
        return this->flags.zf;
    }

    void finish_not_found() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x246eebu);
        gp[esi] = this->pop(0x246eecu);
        gp[ebp] = this->pop(0x246eedu);
        const std::uint32_t al = this->flags.logic((gp[eax] & 0xffu) ^ (gp[eax] & 0xffu), 1);
        set_low_byte(gp[eax], al);
        gp[ebx] = this->pop(0x246ef0u);
        this->ret(0x246ef1u, logic::stack_cleanup_bytes);
        this->publish(0x246ef1u);
    }

    void finish_found() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x246f1du);
        gp[esi] = this->pop(0x246f1eu);
        gp[ebp] = this->pop(0x246f1fu);
        set_low_byte(gp[eax], 1u);
        gp[ebx] = this->pop(0x246f22u);
        this->ret(0x246f23u, logic::stack_cleanup_bytes);
        this->publish(0x246f23u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == arg_player_read) this->gp[ebp] = v;
        else if (a == players_array_read) this->gp[edi] = v;
        else if (a == players_data_init_read) this->gp[ecx] = v;
        else if (a == high_water_read) this->gp[ebx] = v;
        else if (a == bitmap_ptr_read) this->gp[esi] = v;
        else if (a == datum_size_read) this->gp[ecx] = v;
        else if (a == players_data_loop_read) this->gp[esi] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::observer_has_teammate::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x246e90u, 0x246f23u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_observer_has_teammate_detail
