#pragma once
// Boundary adapter for lens flare attached-effects synchronizer, 179B40
// (native_tu15_lens_flare_sync_attached_effects_systems.hpp).
// ABI: void () -> RET 0.
// HALO2_REFERENCE_LENS_FLARE_SYNC_ATTACHED_EFFECTS=1 restores the translated body.
// HALO2_VERIFY_LENS_FLARE_SYNC_ATTACHED_EFFECTS=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/effects/native_tu15_lens_flare_sync_attached_effects_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_lens_flare_sync_attached_effects_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_lens_flare_sync_attached_effects;
using Access = logic::lens_flare_sync_attached_effects::Access;
using Outcome = logic::lens_flare_sync_attached_effects::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LENS_FLARE_SYNC_ATTACHED_EFFECTS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LENS_FLARE_SYNC_ATTACHED_EFFECTS"); return v; }
enum Branch : unsigned {
    no_game_globals,
    game_inactive,
    wrong_game_mode,
    no_ui_node,
    wrong_screen_kind,
    empty_effects_table,
    synced_effects_and_locations,
    synced_effects_without_update,
    branch_count,
};
static_assert(unsigned(Outcome::synced_effects_without_update) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Lens flare sync attached effects"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x179b41u, // game_globals_read
    0x179b4eu, // game_active_flag_read
    0x179b5cu, // game_mode_read
    0x179b66u, // ui_root_read
    0x179b74u, // ui_root_child_read
    0x179b80u, // ui_walk_child_read
    0x179b8du, // ui_root_fallback_read
    0x179b9eu, // ui_screen_kind_read
    0x179bb0u, // effects_table_init_read
    0x179bc7u, // init_table_stride_read
    0x179bcau, // init_table_data_read
    0x179bd0u, // init_entry_salt_read
    0x179bdcu, // local_datum_init_write
    0x179bf0u, // local_datum_loop_read
    0x179bf4u, // effects_data_loop_read
    0x179c07u, // effect_first_loc_read
    0x179c11u, // effect_flag_bit0_read
    0x179c17u, // effect_flags_word_read
    0x179c43u, // effects_table_after_update_read
    0x179c50u, // loc_table_read
    0x179c55u, // loc_data_read
    0x179c71u, // loc_next_read
    0x179c79u, // effects_table_after_locs_read
    0x179c7fu, // local_datum_next_check_read
    0x179c9cu, // next_table_stride_read
    0x179c9fu, // next_table_data_read
    0x179ca5u, // next_entry_salt_read
    0x179cb1u, // local_datum_next_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_datum_next_write) + 1u);

template<class State, class Route, class Fn17c710, class Fn17cd10> struct Adapter : Port<State> {
    Route route;
    Fn17c710 fn_17c710;
    Fn17cd10 fn_17cd10;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r, Fn17c710 f0, Fn17cd10 f1)
        : Port<State>(s, c, t, {}), route(r), fn_17c710(f0), fn_17cd10(f1) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    void push_ecx() { this->push(0x179b40u, this->gp[ecx]); }
    void push_ebp() { this->push(0x179bafu, this->gp[ebp]); }

    bool is_zero_dword(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.zf;
    }

    bool is_zero_byte(std::uint8_t v) {
        this->flags.logic(v & v, 1);
        return this->flags.zf;
    }

    bool is_required_mode(std::uint32_t mode) {
        this->flags.minus(mode, logic::required_game_mode, 4);
        return this->flags.zf;
    }

    std::uint32_t advance_ui_node(std::uint32_t next) {
        this->gp[eax] = next;
        return next;
    }

    std::uint32_t select_ui_root(std::uint32_t ui_root) {
        this->gp[eax] = ui_root;
        return ui_root;
    }

    bool is_target_screen_kind(std::uint32_t k) {
        this->flags.minus(k, logic::screen_kind_a, 4);
        if (this->flags.zf) return true;
        this->flags.minus(k, logic::screen_kind_b, 4);
        return this->flags.zf;
    }

    std::uint32_t call_next_datum_init(std::uint32_t eff_tbl, std::uint32_t target) {
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->gp[ecx] = eff_tbl;
        this->call_routed(route, 0x179bbau, 0x179bbfu, target);
        return this->gp[eax];
    }

    std::uint32_t init_invalid_ecx() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | logic::invalid_datum, 4);
        return this->gp[ecx];
    }

    bool is_invalid_datum(std::uint32_t v) {
        this->flags.minus(v, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    std::uint32_t mul_stride_idx(std::uint32_t stride, std::uint32_t idx) {
        this->gp[ecx] = this->flags.product(stride, idx);
        return this->gp[ecx];
    }

    std::uint32_t pack_datum(std::uint16_t salt, std::uint32_t idx) {
        std::uint32_t c = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(salt)));
        c = this->flags.shift(c, 0x10u, 4);
        c = this->flags.logic(c | idx, 4);
        this->gp[ecx] = c;
        return c;
    }

    void push_loop_regs() {
        this->push(0x179be6u, this->gp[ebx]);
        this->push(0x179be7u, this->gp[esi]);
        this->push(0x179be8u, this->gp[edi]);
    }

    std::uint32_t compute_effect_offset(std::uint32_t cur_datum) {
        const std::uint32_t slot = this->flags.logic(cur_datum & logic::datum_index_mask, 4);
        this->gp[ebx] = slot;
        this->gp[eax] = this->flags.product(slot, logic::effect_stride);
        return this->gp[eax];
    }

    std::uint32_t set_effect_ptr(std::uint32_t eff_data, std::uint32_t eff_off) {
        this->gp[esi] = eff_data + eff_off;
        return this->gp[esi];
    }

    bool has_flag_bit0(std::uint8_t b0) {
        this->flags.logic(b0 & 1u, 1);
        return !this->flags.zf;
    }

    bool check_effect_eligible(std::uint16_t fword) {
        const std::uint8_t lo = std::uint8_t(fword & 0xffu);
        std::uint8_t d = std::uint8_t(this->flags.right(lo, 2u, 1, false));
        this->gp[edx] = (this->gp[edx] & ~0xffu) | d;
        this->flags.logic(d & 1u, 1);
        if (!this->flags.zf) return false;
        d = std::uint8_t(this->flags.right(lo, 3u, 1, false));
        this->gp[edx] = (this->gp[edx] & ~0xffu) | d;
        this->flags.logic(d & 1u, 1);
        if (!this->flags.zf) return false;
        const std::uint8_t a = std::uint8_t(this->flags.right(lo, 6u, 1, false));
        this->gp[eax] = (this->gp[eax] & ~0xffu) | a;
        this->flags.logic(a & 1u, 1);
        return this->flags.zf;
    }

    void call_effect_update(std::uint32_t cur_datum, std::uint32_t eff_ptr) {
        this->push(0x179c36u, cur_datum);
        this->push(0x179c37u, eff_ptr);
        this->call(0x179c38u, 0x179c3du, 0x17c710u, fn_17c710);
        this->push(0x179c3du, eff_ptr);
        this->call(0x179c3eu, 0x179c43u, 0x17cd10u, fn_17cd10);
    }

    std::uint32_t prepare_and_call_location_sync(std::uint32_t loc_datum, std::uint32_t loc_data, std::uint32_t target) {
        std::uint32_t off = this->flags.logic(loc_datum & logic::datum_index_mask, 4);
        off = this->flags.product(off, logic::location_stride);
        this->push(0x179c63u, 1u);
        this->push(0x179c65u, 0u);
        this->push(0x179c67u, 0u);
        this->push(0x179c69u, loc_datum);
        this->gp[esi] = this->flags.plus(off, loc_data, 4);
        this->call_routed(route, 0x179c6cu, 0x179c71u, target);
        return this->gp[esi];
    }

    std::uint32_t call_next_datum_loop(std::uint32_t prev_datum, std::uint32_t eff_tbl, std::uint32_t target) {
        this->flags.minus(prev_datum, logic::invalid_datum, 4);
        if (this->flags.zf) {
            this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        } else {
            this->gp[edx] = this->gp[ebx] + 1u;
        }
        this->gp[ecx] = eff_tbl;
        this->call_routed(route, 0x179c8fu, 0x179c94u, target);
        return this->gp[eax];
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == game_globals_read || a == ui_root_child_read || a == ui_screen_kind_read || a == loc_table_read)
            this->gp[eax] = value;
        else if (a == game_active_flag_read)
            this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (value & 0xffu);
        else if (a == ui_walk_child_read || a == ui_root_fallback_read || a == init_table_stride_read
            || a == local_datum_loop_read || a == loc_data_read || a == next_table_stride_read)
            this->gp[ecx] = value;
        else if (a == init_entry_salt_read || a == next_entry_salt_read)
            this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == ui_root_read || a == init_table_data_read || a == effects_data_loop_read || a == next_table_data_read)
            this->gp[edx] = value;
        else if (a == effects_table_init_read || a == effects_table_after_update_read || a == effects_table_after_locs_read)
            this->gp[ebp] = value;
        else if (a == effect_first_loc_read || a == loc_next_read) this->gp[edi] = value;
        else if (a == effect_flags_word_read) this->gp[eax] = (this->gp[eax] & ~0xffffu) | (value & 0xffffu);
    }

    void finish_early() {
        this->gp[ecx] = this->pop(0x179cbfu);
        this->ret(0x179cc0u, 0u);
        this->publish(0x179cc0u);
    }

    void finish_after_ebp() {
        this->gp[ebp] = this->pop(0x179cbeu);
        finish_early();
    }

    void finish_full() {
        this->gp[edi] = this->pop(0x179cbbu);
        this->gp[esi] = this->pop(0x179cbcu);
        this->gp[ebx] = this->pop(0x179cbdu);
        finish_after_ebp();
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::lens_flare_sync_attached_effects::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class Fn17c710, class Fn17cd10>
bool bridge(State &s, Reference reference, Route route, Fn17c710 f0, Fn17cd10 f1) {
    return run_owner(s, 0x179b40u, 0x179cc0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, Fn17c710, Fn17cd10>(v, c, t, route, f0, f1);
        });
}
} // namespace halo2::native_lens_flare_sync_attached_effects_detail
