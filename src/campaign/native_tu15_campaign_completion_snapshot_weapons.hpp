#pragma once
// Boundary adapter for campaign completion weapon snapshot, 155190
// (native_tu15_campaign_completion_snapshot_weapons_systems.hpp).
// ABI: stdcall(dest_options) -> void, RET 4.
// HALO2_REFERENCE_CAMPAIGN_COMPLETION_SNAPSHOT_WEAPONS=1 restores translated body.
// HALO2_VERIFY_CAMPAIGN_COMPLETION_SNAPSHOT_WEAPONS=1 verifies against reference.
#include "campaign/native_tu15_campaign_completion_snapshot_weapons_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_campaign_completion_snapshot_weapons_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_completion_snapshot_weapons;
using Access = logic::campaign_completion_snapshot_weapons::Access;
using Outcome = logic::campaign_completion_snapshot_weapons::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_COMPLETION_SNAPSHOT_WEAPONS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_COMPLETION_SNAPSHOT_WEAPONS"); return v; }
enum Branch : unsigned { no_matched_players, cleared_no_unit, direct_slot_weapons, recency_loop_weapons, branch_count };
static_assert(unsigned(Outcome::recency_loop_weapons) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign completion snapshot weapons"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x155193u, 0x155197u, 0x1551a6u, 0x1551cau, 0x1551cau,
    0x1551ceu, 0x1551d3u, 0x1551ddu, 0x1551e3u, 0x1551eau,
    0x1551efu, 0x1551f7u, 0x1551feu, 0x155204u, 0x15520bu, 0x155221u,
    0x15523au, 0x155240u, 0x155243u, 0x15524bu,
    0x155251u, 0x155257u, 0x155271u, 0x155271u, 0x15527eu, 0x155284u, 0x155295u,
    0x1552abu, 0x1552b7u, 0x1552c5u, 0x1552cau, 0x1552dbu, 0x1552dfu, 0x1552e6u, 0x1552eau,
    0x1552f4u, 0x1552f9u, 0x1552fcu, 0x155306u, 0x15530eu,
    0x155312u, 0x155325u, 0x155331u,
    0x155341u, 0x15534bu, 0x155356u,
    0x155369u, 0x155373u, 0x15537eu,
    0x155391u, 0x15539bu, 0x1553a6u,
    0x1553b7u, 0x1553bfu, 0x1553c7u, 0x1553cfu, 0x1553d9u,
    0x1553dfu, 0x1553e2u, 0x1553e6u, 0x1553fau,
    0x155401u, 0x155404u, 0x155408u, 0x15540cu, 0x155420u, 0x155429u, 0x155432u,
    0x15543du, 0x15544du, 0x155451u, 0x155457u, 0x15545eu, 0x15546eu, 0x155474u, 0x155489u, 0x15548fu,
    0x155495u, 0x15549bu, 0x15549eu, 0x1554a4u, 0x1554a7u,
    0x1554b1u, 0x1554b3u, 0x1554b6u, 0x1554b9u, 0x1554bcu, 0x1554bfu, 0x1554c2u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::clear_d6_write) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    bool df_set() const { return (this->s.other_flags & 0x400u) != 0u; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::arg_dest_read: this->gp[edx] = v; break;
        case Access::game_globals_read: this->gp[eax] = v; break;
        case Access::scenario_ptr_read: this->gp[eax] = v; break;
        case Access::scenario_count_read: this->gp[ecx] = v; break;
        case Access::scenario_sub_read: this->gp[eax] = v; break;
        case Access::iter_read: this->gp[eax] = v; break;
        case Access::player_tbl_scan_read: this->gp[ecx] = v; break;
        case Access::player_count_read: this->gp[esi] = v; break;
        case Access::player_bmp_ptr_read: this->gp[edx] = v; break;
        case Access::player_tbl_entry_read: this->gp[ecx] = v; break;
        case Access::player_stride_read: this->gp[ebx] = v; break;
        case Access::player_data_ptr_read: this->gp[edx] = v; break;
        case Access::dest_arg_scan_read: this->gp[ebp] = v; break;
        case Access::alt_flag_read: this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case Access::dest_arg_match_read: this->gp[ecx] = v; break;
        case Access::matched_slot_check_read: this->gp[eax] = v; break;
        case Access::unit_handle_read: this->gp[ebp] = v; break;
        case Access::obj_tbl_read: this->gp[eax] = v; break;
        case Access::obj_data_ptr_read: this->gp[edx] = v; break;
        case Access::unit_ptr_read: this->gp[esi] = v; break;
        case Access::game_time_ptr_read: this->gp[eax] = v; break;
        case Access::game_time_ticks_read: this->gp[ebx] = v; break;
        case Access::ts0_read: this->gp[ecx] = v; break;
        case Access::h0_read: this->gp[eax] = v; break;
        case Access::pass_check0_read:
        case Access::age0_reload_read:
        case Access::ts1_read:
        case Access::h1_read:
        case Access::ts2_read:
        case Access::h2_read:
        case Access::ts3_read:
        case Access::h3_read: this->gp[ebp] = v; break;
        case Access::pass_store_check_read: this->gp[eax] = v; break;
        case Access::back_reload_read: this->gp[ebp] = v; break;
        case Access::obj_data_ptr2_read: this->gp[edx] = v; break;
        case Access::unit_ptr2_read: this->gp[edi] = v; break;
        case Access::prim_idx_read:
            this->gp[ebx] = (this->gp[ebx] & ~0xffffu) | (std::uint32_t(std::int16_t(std::bit_cast<std::int8_t>(std::uint8_t(v)))) & 0xffffu);
            break;
        case Access::prim_handle_read: this->gp[edx] = v; break;
        case Access::obj_data_ptr3_read: this->gp[eax] = v; break;
        case Access::unit_ptr3_read: this->gp[ecx] = v; break;
        case Access::sec_idx_read:
            this->gp[edx] = (this->gp[edx] & ~0xffffu) | (std::uint32_t(std::int16_t(std::bit_cast<std::int8_t>(std::uint8_t(v)))) & 0xffffu);
            break;
        case Access::sec_handle_read: this->gp[edi] = v; break;
        case Access::prim_reload_read: this->gp[edi] = v; break;
        case Access::slot_for_prim_call_read: this->gp[ebx] = v; break;
        case Access::slot_for_prim_zero_read: this->gp[eax] = v; break;
        case Access::sec_reload_read: this->gp[ecx] = v; break;
        case Access::slot_for_sec_read:
        case Access::slot_after_sec_call_read:
        case Access::slot_after_back_call_read: this->gp[eax] = v; break;
        case Access::frag_read: this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case Access::plasma_read: this->gp[edx] = (this->gp[edx] & ~0xffu) | (v & 0xffu); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter_frame() {
        this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], 0x28u, 4);
    }
    void save_callee_and_init(std::uint32_t dest_arg, std::uint32_t) {
        this->push(0x15519cu, this->gp[ebx]);
        this->push(0x15519du, this->gp[ebp]);
        this->push(0x15519eu, this->gp[esi]);
        this->gp[edx] = this->flags.plus(dest_arg, 0x380u, 4);
        this->push(0x1551a5u, this->gp[edi]);
    }
    void prepare_baseline_loop() {
        this->gp[eax] = this->flags.plus(this->gp[eax], 0x388u, 4);
        this->gp[ebx] = 0x10u;
    }
    void begin_baseline_copy(std::uint32_t &src, std::uint32_t &dst) {
        this->gp[esi] = this->gp[eax];
        this->gp[edi] = this->gp[edx];
        this->gp[ecx] = 0xeu;
        this->gp[eax] = this->flags.plus(this->gp[eax], 0xe4u, 4);
        this->gp[edx] = this->flags.plus(this->gp[edx], 0xe4u, 4);
        this->gp[ebx] = this->flags.increment(this->gp[ebx], 4, true);
        src = this->gp[esi];
        dst = this->gp[edi];
    }
    void step_movsd(std::uint32_t &src, std::uint32_t &dst, std::uint32_t step4) {
        this->gp[esi] = src + step4;
        this->gp[edi] = dst + step4;
        --this->gp[ecx];
        src = this->gp[esi];
        dst = this->gp[edi];
    }
    bool check_scen_positive(std::uint32_t cnt) {
        this->flags.logic(cnt & cnt, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    bool check_scen_type_eq1(std::uint16_t stype) {
        this->flags.minus(stype, 1u, 2);
        return this->flags.zf;
    }
    std::uint32_t inc_iter(std::uint32_t prev) {
        this->gp[eax] = this->flags.increment(prev, 4, false);
        return this->gp[eax];
    }
    bool iter_nonnegative() const { return !this->flags.sf; }
    bool check_below(std::uint32_t idx, std::uint32_t cnt) {
        this->flags.minus(idx, cnt, 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t prepare_pbit(std::uint32_t idx) {
        this->gp[ecx] = this->flags.logic(idx & 0x1fu, 4);
        this->gp[edi] = this->flags.shift(1u, std::uint8_t(this->gp[ecx]), 4);
        this->gp[ecx] = this->flags.right(idx, 5u, 4, true);
        return this->gp[ecx] * 4u;
    }
    bool pbit_set(std::uint32_t bits) {
        this->flags.logic(bits & this->gp[edi], 4);
        return !this->flags.zf;
    }
    bool inc_pidx(std::uint32_t &idx, std::uint32_t cnt) {
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        idx = this->gp[eax];
        this->flags.minus(idx, cnt, 4);
        return this->flags.sf != this->flags.of;
    }
    bool check_idx_valid(std::uint32_t idx) {
        this->flags.minus(idx, 0xffffffffu, 4);
        return !this->flags.zf;
    }
    std::uint32_t compute_pentry(std::uint32_t stride, std::uint32_t idx, std::uint32_t pdata) {
        this->gp[ebx] = this->flags.product(stride, idx);
        this->gp[ebx] = this->flags.plus(this->gp[ebx], pdata, 4);
        return this->flags.zf ? 0u : this->gp[ebx];
    }
    void begin_match_scan(std::uint32_t) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }
    std::uint32_t add_scan_base(std::uint32_t base_opt) {
        this->gp[ebp] = this->flags.plus(base_opt, 0x2e2u, 4);
        return this->gp[ebp];
    }
    void prepare_cmpsb(std::uint32_t pentry, std::uint32_t scan_ptr, std::uint32_t &src, std::uint32_t &dst) {
        this->gp[ecx] = 0xcu;
        this->gp[edi] = scan_ptr;
        this->gp[esi] = pentry + 4u;
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        src = this->gp[esi];
        dst = this->gp[edi];
    }
    bool step_cmpsb(std::uint8_t sb, std::uint8_t db, std::uint32_t &src, std::uint32_t &dst, std::uint32_t step1) {
        this->flags.minus(sb, db, 1);
        this->gp[esi] = src + step1;
        this->gp[edi] = dst + step1;
        --this->gp[ecx];
        src = this->gp[esi];
        dst = this->gp[edi];
        return this->flags.zf;
    }
    bool cmpsb_matched() {
        if (!this->flags.zf) {
            this->gp[edx] = this->flags.borrow(this->gp[edx], this->gp[edx], 4);
            this->gp[edx] = this->flags.borrow(this->gp[edx], 0xffffffffu, 4);
        }
        this->flags.logic(this->gp[edx] & this->gp[edx], 4);
        return this->flags.zf;
    }
    void test_alt_flag(std::uint8_t alt) { this->flags.logic(alt & alt, 1); }
    std::uint32_t compute_matched_slot(std::uint32_t base_opt2, std::uint32_t scan_off) {
        this->gp[edx] = (this->gp[edx] & ~0xffu) | (this->flags.zf ? 0u : 1u);
        this->gp[edx] = this->flags.plus(this->gp[edx], 0x20u, 4);
        this->gp[edx] = this->flags.product(this->gp[edx], 0x1cu);
        this->gp[edx] = this->flags.plus(this->gp[edx], scan_off, 4);
        this->gp[edx] = this->flags.plus(this->gp[edx], base_opt2, 4);
        return this->gp[edx];
    }
    void advance_match_scan(std::uint32_t &scan_off, std::uint32_t &scan_ptr) {
        this->gp[eax] = this->flags.plus(this->gp[eax], 0xe4u, 4);
        this->gp[ebp] = this->flags.plus(this->gp[ebp], 0xe4u, 4);
        this->flags.minus(this->gp[eax], 0xe40u, 4);
        scan_off = this->gp[eax];
        scan_ptr = this->gp[ebp];
    }
    bool check_slot_nonnull(std::uint32_t slot) {
        this->flags.logic(slot & slot, 4);
        return !this->flags.zf;
    }
    bool check_unit_handle(std::uint32_t h) {
        this->gp[edi] = this->flags.logic(this->gp[edi] | 0xffffffffu, 4);
        this->flags.minus(h, this->gp[edi], 4);
        return !this->flags.zf;
    }
    void zero_ecx() { this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4); }
    std::uint32_t compute_obj_off(std::uint32_t unit_handle) {
        this->gp[ecx] = this->flags.logic(unit_handle & 0xffffu, 4);
        this->gp[ecx] = this->gp[ecx] + this->gp[ecx] * 2u;
        this->gp[ecx] = this->flags.shift(this->gp[ecx], 2u, 4);
        return this->gp[ecx];
    }
    bool cmp_unit_flag_neg1(std::uint16_t uflag) {
        this->flags.minus(uflag, this->gp[edi] & 0xffffu, 2);
        return this->flags.zf;
    }
    std::uint32_t compute_age0(std::uint32_t now, std::uint32_t ts0) {
        this->gp[eax] = this->flags.minus(now, ts0, 4);
        return this->gp[eax];
    }
    bool check_h0_valid(std::uint32_t h0) {
        this->gp[edx] = this->flags.logic(this->gp[edx] | 0xffffffffu, 4);
        this->flags.minus(h0, 0xffffffffu, 4);
        this->gp[ecx] = 0x7fffffffu;
        return !this->flags.zf;
    }
    bool allow_cand0(std::uint32_t p0, std::uint32_t h0) {
        this->flags.logic(p0 & p0, 4);
        if (this->flags.zf) return true;
        this->flags.minus(h0, this->gp[edi], 4);
        return !this->flags.zf;
    }
    void update_best0(std::uint32_t a0, std::uint32_t h0) {
        this->flags.minus(a0, 0x7fffffffu, 4);
        if (this->flags.sf != this->flags.of) {
            this->gp[ecx] = a0;
            this->gp[edx] = h0;
        }
    }
    std::uint32_t compute_age_sub(std::uint32_t now, std::uint32_t ts) {
        this->gp[eax] = this->flags.minus(now, ts, 4);
        return this->gp[eax];
    }
    bool check_h_valid(std::uint32_t h) {
        this->flags.minus(h, 0xffffffffu, 4);
        return !this->flags.zf;
    }
    bool allow_cand_n(std::uint32_t p, std::uint32_t h) {
        this->flags.minus(p, 0u, 4);
        if (this->flags.zf) return true;
        this->flags.minus(h, this->gp[edi], 4);
        return !this->flags.zf;
    }
    void update_best_n(std::uint32_t age, std::uint32_t h) {
        this->flags.minus(age, this->gp[ecx], 4);
        if (this->flags.sf != this->flags.of) {
            this->gp[ecx] = age;
            this->gp[edx] = h;
        }
    }
    void update_best_final(std::uint32_t age, std::uint32_t h) {
        this->flags.minus(age, this->gp[ecx], 4);
        if (this->flags.sf != this->flags.of) {
            this->gp[edx] = h;
        }
    }
    bool is_pass_zero(std::uint32_t cur_pass) {
        this->flags.logic(cur_pass & cur_pass, 4);
        return this->flags.zf;
    }
    std::uint32_t best_handle() const { return this->gp[edx]; }
    std::uint32_t set_prim_edi(std::uint32_t best) { this->gp[edi] = best; return best; }
    std::uint32_t inc_pass_and_cmp(std::uint32_t cur_pass) {
        this->gp[eax] = this->flags.increment(cur_pass, 4, false);
        this->flags.minus(this->gp[eax], 2u, 4);
        return this->gp[eax];
    }
    bool check_slot_idx_ebx(std::uint8_t, std::uint32_t &off) {
        this->gp[edx] = this->flags.logic(this->gp[edx] | 0xffffffffu, 4);
        this->flags.minus(this->gp[ebx] & 0xffffu, 0xffffu, 2);
        if (this->flags.zf) return false;
        this->gp[edx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(this->gp[ebx]))));
        off = this->gp[edx] * 4u;
        return true;
    }
    bool check_slot_idx_edx(std::uint8_t, std::uint32_t &off) {
        this->gp[edi] = this->flags.logic(this->gp[edi] | 0xffffffffu, 4);
        this->flags.minus(this->gp[edx] & 0xffffu, 0xffffu, 2);
        if (this->flags.zf) return false;
        this->gp[edx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(this->gp[edx]))));
        off = this->gp[edx] * 4u;
        return true;
    }
    void prepare_ce340(std::uint32_t unit_handle) { this->gp[eax] = unit_handle; }
    std::uint32_t call_ce340() {
        this->call_routed(route, 0x15542du, 0x155432u, 0xce340u);
        return this->gp[eax];
    }
    void set_back_ebp(std::uint32_t back) { this->gp[ebp] = back; }
    bool check_weapon_valid(std::uint32_t h) {
        this->flags.minus(h, 0xffffffffu, 4);
        return !this->flags.zf;
    }
    bool check_sec_weapon(std::uint32_t h) {
        this->flags.minus(h, 0xffffffffu, 4);
        return !this->flags.zf;
    }
    void call_pack_weapon(std::uint32_t dst_addr, std::uint32_t h, std::uint32_t site, std::uint32_t next) {
        this->gp[ebx] = this->flags.plus(dst_addr - 2u, 2u, 4);
        this->gp[eax] = h;
        this->call_routed(route, site, next, 0x1550b0u);
    }
    void call_pack_weapon_lea(std::uint32_t dst_addr, std::uint32_t h, std::uint32_t site, std::uint32_t next) {
        this->gp[ebx] = dst_addr;
        this->gp[eax] = h;
        this->call_routed(route, site, next, 0x1550b0u);
    }
    void leave_frame() {
        this->gp[edi] = this->pop(0x15522bu);
        this->gp[esi] = this->pop(0x15522cu);
        this->gp[ebp] = this->pop(0x15522du);
        this->gp[ebx] = this->pop(0x15522eu);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0x28u, 4);
        this->ret(0x155232u, 4u);
        this->publish(0x155232u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::campaign_completion_snapshot_weapons::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x155190u, 0x155232u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_campaign_completion_snapshot_weapons_detail
