#pragma once
// Boundary adapter for observer next spectator player selector, 246F30
// (native_tu15_observer_next_player_systems.hpp).
// ABI: stdcall (uint32_t self_player, uint32_t cur_target, uint32_t team_only) -> EAX = player_datum (RET 12).
// HALO2_REFERENCE_OBSERVER_NEXT_PLAYER=1 restores the translated body.
// HALO2_VERIFY_OBSERVER_NEXT_PLAYER=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/units/native_tu15_observer_next_player_systems.hpp"

namespace halo2::native_observer_next_player_detail {
using native_object_tick_detail::Trace;
using native_object_tick_detail::sx8;
using native_object_tick_detail::sx16;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_observer_next_player;
using Access = logic::observer_next_player::Access;
using Outcome = logic::observer_next_player::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBSERVER_NEXT_PLAYER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBSERVER_NEXT_PLAYER"); return v; }
enum Branch : unsigned {
    selected_after_current,
    selected_wrapped_first,
    fallback_none_found,
    branch_count,
};
static_assert(unsigned(Outcome::fallback_none_found) == Branch::fallback_none_found);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Observer next player"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x246f31u, 0x246f37u, 0x246f46u, 0x246f4au, 0x246f58u, 0x246f60u,
    0x246f66u, 0x246f77u, 0x246f82u, 0x246f96u, 0x246fa7u, 0x246faau,
    0x246fb0u, 0x246fb4u, 0x246fc3u, 0x246fc9u, 0x246fd1u, 0x246fd8u,
    0x246fe7u, 0x24700cu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::fallback_arg_cur_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    void push_ecx() { this->push(0x246f30u, this->gp[ecx]); }

    void push_ebx_ebp() {
        this->push(0x246f35u, this->gp[ebx]);
        this->push(0x246f36u, this->gp[ebp]);
    }

    bool setup_and_test_team_only(std::uint32_t raw) {
        auto &gp = this->gp;
        this->push(0x246f3du, gp[esi]);
        gp[edx] = this->flags.logic(gp[edx] | logic::invalid_datum, 4);
        this->flags.logic((raw & 0xffu) & (raw & 0xffu), 1);
        this->push(0x246f43u, gp[edi]);
        return !this->flags.zf;
    }

    std::uint32_t scale_self_datum(std::uint32_t self_d) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(self_d & 0xffffu, 4);
        gp[eax] = this->flags.product(gp[eax], logic::player_record_stride);
        return gp[eax];
    }

    std::uint32_t sign_extend_self_team(std::uint32_t raw) {
        this->gp[eax] = sx8(raw);
        return this->gp[eax];
    }

    void init_best_neg1() { this->gp[eax] = this->gp[edx]; }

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
        gp[ebx] = 1u;
        gp[ebx] = this->flags.shift(gp[ebx], gp[ecx] & 0xffu, 4);
        gp[ecx] = gp[edx];
        gp[ecx] = this->flags.right(gp[ecx], 5u, 4, true);
        return bmp + gp[ecx] * 4u;
    }

    bool bitmap_bit_set(std::uint32_t word) {
        this->flags.logic(word & this->gp[ebx], 4);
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

    std::uint32_t mul_entry_offset(std::uint32_t dsize) {
        this->gp[ecx] = this->flags.product(dsize, this->gp[edx]);
        return this->gp[ecx];
    }

    std::uint32_t finalize_entry_and_datum(std::uint32_t entry_off, std::uint32_t data, std::uint32_t salt) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.plus(entry_off, data, 4);
        gp[esi] = sx16(salt);
        gp[esi] = this->flags.shift(gp[esi], 0x10u, 4);
        gp[esi] = this->flags.logic(gp[esi] | gp[edx], 4);
        return gp[ecx];
    }

    bool datum_equals_self(std::uint32_t self_d) {
        this->flags.minus(this->gp[esi], self_d, 4);
        return this->flags.zf;
    }

    bool is_invalid_unit(std::uint32_t unit_d) {
        this->flags.minus(unit_d, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    bool test_byte_nonzero(std::uint32_t b) {
        this->flags.logic((b & 0xffu) & (b & 0xffu), 1);
        return !this->flags.zf;
    }

    bool cand_team_matches(std::uint32_t cand_raw, std::uint32_t saved_team) {
        this->gp[ecx] = sx8(cand_raw);
        this->flags.minus(this->gp[ecx], saved_team, 4);
        return this->flags.zf;
    }

    bool best_is_none() {
        this->flags.minus(this->gp[eax], logic::invalid_datum, 4);
        return this->flags.zf;
    }

    void set_best_to_cand() { this->gp[eax] = this->gp[esi]; }

    bool cand_index_above_current(std::uint32_t cur_target) {
        auto &gp = this->gp;
        gp[ecx] = gp[esi];
        gp[ecx] = this->flags.logic(gp[ecx] & 0xffffu, 4);
        gp[edi] = this->flags.logic(cur_target & 0xffffu, 4);
        this->flags.minus(gp[ecx], gp[edi], 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    bool check_best_none_and_pop_saved() {
        auto &gp = this->gp;
        this->flags.minus(gp[eax], logic::invalid_datum, 4);
        gp[edi] = this->pop(0x247006u);
        gp[esi] = this->pop(0x247007u);
        gp[ebp] = this->pop(0x247008u);
        gp[ebx] = this->pop(0x247009u);
        return this->flags.zf;
    }

    void finish() {
        this->gp[ecx] = this->pop(0x247010u);
        this->ret(0x247011u, logic::stack_cleanup_bytes);
        this->publish(0x247011u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == arg_team_only_init_read) set_low_byte(this->gp[eax], v);
        else if (a == players_array_read) this->gp[ebp] = v;
        else if (a == arg_self_init_read || a == fallback_arg_cur_read) this->gp[eax] = v;
        else if (a == players_data_init_read || a == datum_size_read) this->gp[ecx] = v;
        else if (a == high_water_read || a == arg_self_loop_read || a == arg_cur_target_read) this->gp[edi] = v;
        else if (a == bitmap_ptr_read) this->gp[esi] = v;
        else if (a == players_data_loop_read) this->gp[ebx] = v;
        else if (a == cand_salt_read) this->gp[esi] = sx16(v);
        else if (a == arg_team_only_loop_read) set_low_byte(this->gp[ebx], v);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::observer_next_player::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x246f30u, 0x247011u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_observer_next_player_detail
