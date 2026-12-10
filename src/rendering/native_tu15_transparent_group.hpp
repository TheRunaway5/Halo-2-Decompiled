#pragma once
// Boundary adapter for transparent render group dispatcher, 423B0
// (native_tu15_transparent_group_systems.hpp).
// ABI: [ESP+4] = group_desc_ptr (RET 4); dispatches 352D0, 44C80, 14BA0,
// 14B40, 15660, 15350, 44540, 445C0, 44360.
// HALO2_REFERENCE_TRANSPARENT_GROUP=1 restores the translated body.
// HALO2_VERIFY_TRANSPARENT_GROUP=1 records the native run and replays the
// unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/native_tu15_transparent_group_systems.hpp"

namespace halo2::native_transparent_group_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_transparent_group;
using Access = logic::transparent_group::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TRANSPARENT_GROUP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TRANSPARENT_GROUP"); return v; }
enum Branch : unsigned {
    p1_active,
    p1_inactive,
    p1_clear_called,
    p1_skip_guard_a,
    p1_skip_guard_b,
    p1_mode_out,
    p1_mode_in,
    p2_active,
    p2_inactive,
    p2_mode_out,
    p2_mode_in,
    p3_bit_clear,
    p3_gate_clear,
    p3_active,
    p4_active,
    p4_inactive,
    p5_bit_clear,
    p5_gate_clear,
    p5_mode_out,
    p5_mode_in,
    p6_active,
    p6_inactive,
    p7_active,
    p7_inactive,
    p8_active,
    p8_inactive,
    branch_count
};
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Transparent group"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x423b0u, 0x423b4u, 0x423bcu, 0x423c0u, 0x423c2u, 0x423d0u, 0x423d5u, 0x423dbu,
    // Pass 1
    0x423f6u, 0x423ffu, 0x4240fu, 0x42419u, 0x4241fu, 0x42425u,
    0x42434u, 0x4243cu, 0x42451u, 0x42475u, 0x42485u,
    // Pass 2
    0x42499u, 0x424a3u, 0x424a9u, 0x424afu, 0x424b7u, 0x424c1u, 0x424c7u,
    0x424d2u, 0x424ebu, 0x424f9u, 0x42500u, 0x42510u,
    // Pass 3
    0x42524u, 0x4252eu, 0x42534u, 0x4253bu, 0x42541u, 0x42547u,
    0x4254fu, 0x42559u, 0x4255fu, 0x4256au, 0x42578u, 0x42585u,
    // Pass 4
    0x42595u, 0x4259fu, 0x425a5u, 0x425abu,
    0x425b3u, 0x425bdu, 0x425c3u, 0x425ceu, 0x425dcu, 0x425e9u,
    // Pass 5
    0x425f9u, 0x42603u, 0x42609u, 0x42610u, 0x42616u, 0x4261cu,
    0x42624u, 0x4262eu, 0x42634u, 0x4263fu, 0x42663u, 0x42670u,
    // Pass 6
    0x42680u, 0x42687u, 0x4268du, 0x42693u,
    0x4269bu, 0x426a5u, 0x426abu, 0x426b6u, 0x426c2u, 0x426c9u, 0x426d6u,
    // Epilogue
    0x42716u, 0x4271eu, 0x42724u,
    0x4272eu, 0x42735u, 0x4273bu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ep_inact_restore_mask) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void mark_p1_active() { this->reached(Branch::p1_active); }
    void mark_p1_inactive() { this->reached(Branch::p1_inactive); }
    void mark_p1_clear_called() { this->reached(Branch::p1_clear_called); }
    void mark_p1_skip_guard_a() { this->reached(Branch::p1_skip_guard_a); }
    void mark_p1_skip_guard_b() { this->reached(Branch::p1_skip_guard_b); }
    void mark_p1_mode_out() { this->reached(Branch::p1_mode_out); }
    void mark_p1_mode_in() { this->reached(Branch::p1_mode_in); }
    void mark_p2_active() { this->reached(Branch::p2_active); }
    void mark_p2_inactive() { this->reached(Branch::p2_inactive); }
    void mark_p2_mode_out() { this->reached(Branch::p2_mode_out); }
    void mark_p2_mode_in() { this->reached(Branch::p2_mode_in); }
    void mark_p3_bit_clear() { this->reached(Branch::p3_bit_clear); }
    void mark_p3_gate_clear() { this->reached(Branch::p3_gate_clear); }
    void mark_p3_active() { this->reached(Branch::p3_active); }
    void mark_p4_active() { this->reached(Branch::p4_active); }
    void mark_p4_inactive() { this->reached(Branch::p4_inactive); }
    void mark_p5_bit_clear() { this->reached(Branch::p5_bit_clear); }
    void mark_p5_gate_clear() { this->reached(Branch::p5_gate_clear); }
    void mark_p5_mode_out() { this->reached(Branch::p5_mode_out); }
    void mark_p5_mode_in() { this->reached(Branch::p5_mode_in); }
    void mark_p6_active() { this->reached(Branch::p6_active); }
    void mark_p6_inactive() { this->reached(Branch::p6_inactive); }
    void mark_p7_active() { this->reached(Branch::p7_active); }
    void mark_p7_inactive() { this->reached(Branch::p7_inactive); }
    void mark_p8_active() { this->reached(Branch::p8_active); }
    void mark_p8_inactive() { this->reached(Branch::p8_inactive); }

    std::uint32_t desc_arg_addr() const { return this->gp[esp] + 0x4u; }
    std::uint32_t active_flag_slot() const { return this->gp[esp] + 0x10u; }

    void push_ebx_esi() {
        this->push(0x423bau, this->gp[ebx]);
        this->push(0x423bbu, this->gp[esi]);
    }
    void push_edi() { this->push(0x423bfu, this->gp[edi]); }

    std::uint32_t prepare_begin_pass(std::uint32_t raw_mask) {
        auto &gp = this->gp;
        this->push(0x423c7u, 1u);
        gp[ebx] = this->flags.logic(0u, 4);
        this->push(0x423cbu, logic::invalid_handle);
        gp[esi] = this->flags.logic(raw_mask | logic::group_layer_mask_or, 4);
        return gp[esi];
    }

    void call_begin_pass() {
        auto child = [&](State &v) { dispatch(v, logic::begin_pass_target, 0x423e1u, false); };
        this->call(0x423e1u, 0x423e6u, logic::begin_pass_target, child);
    }

    void call_collect(std::uint32_t render_layer, std::uint32_t eff_mask) {
        this->push(0x423e6u, 1u);
        this->push(0x423e8u, this->gp[ebx]);
        this->push(0x423e9u, logic::invalid_handle);
        this->push(0x423ebu, this->gp[ebx]);
        this->push(0x423ecu, logic::invalid_handle);
        this->push(0x423eeu, render_layer);
        this->push(0x423efu, eff_mask);
        this->push(0x423f0u, this->gp[ebx]);
        auto child = [&](State &v) { dispatch(v, logic::collect_target, 0x423f1u, false); };
        this->call(0x423f1u, 0x423f6u, logic::collect_target, child);
    }

    std::uint32_t extract_mask_bit(std::uint32_t mask, unsigned shift) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(mask, shift, 4, false);
        const std::uint32_t bit = this->flags.logic((gp[eax] & 0xffu) & 1u, 1);
        set_low_byte(gp[eax], bit);
        return bit;
    }

    std::uint32_t mask_low_bit(std::uint32_t byte_val) {
        const std::uint32_t bit = this->flags.logic((byte_val & 0xffu) & 1u, 1);
        set_low_byte(this->gp[eax], bit);
        return bit;
    }

    void set_esi_layer_ctx() { this->gp[esi] = logic::layer_context_addr; }

    void p1_setup_before_stores() {
        this->push(0x4240au, this->gp[ebx]);
        this->push(0x4240bu, 1u);
        set_low_byte(this->gp[eax], 1u);
    }

    void push_zero(std::uint32_t pc) { this->push(pc, this->gp[ebx]); }
    void push_target_set_al1(std::uint32_t pc, std::uint32_t target) {
        this->push(pc, target);
        set_low_byte(this->gp[eax], 1u);
    }

    void call_layer_begin(std::uint32_t site, std::uint32_t ret_pc) {
        auto child = [&](State &v) { dispatch(v, logic::layer_begin_target, site, false); };
        this->call(site, ret_pc, logic::layer_begin_target, child);
    }

    bool cmp_byte_zero(std::uint32_t v) {
        this->flags.minus(v & 0xffu, this->gp[ebx] & 0xffu, 1);
        return this->flags.zf != 0;
    }

    void call_layer_clear() {
        this->push(0x42444u, this->gp[ebx]);
        this->push(0x42445u, this->gp[ebx]);
        this->push(0x42446u, this->gp[ebx]);
        this->gp[eax] = 1u;
        auto child = [&](State &v) { dispatch(v, logic::layer_clear_target, 0x4244cu, false); };
        this->call(0x4244cu, 0x42451u, logic::layer_clear_target, child);
    }

    bool mode_outside_4_to_7(std::uint32_t mode) {
        this->flags.minus(mode, logic::mode_range_lo, 4);
        if (this->flags.sf != this->flags.of) return true;
        this->flags.minus(mode, logic::mode_range_hi, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }

    void call_layer_mode_one(std::uint32_t site, std::uint32_t ret_pc) {
        this->gp[eax] = 1u;
        auto child = [&](State &v) { dispatch(v, logic::layer_mode_target, site, false); };
        this->call(site, ret_pc, logic::layer_mode_target, child);
    }

    void call_layer_mode_zero(std::uint32_t site, std::uint32_t ret_pc) {
        this->gp[eax] = this->flags.logic(0u, 4);
        auto child = [&](State &v) { dispatch(v, logic::layer_mode_target, site, false); };
        this->call(site, ret_pc, logic::layer_mode_target, child);
    }

    void call_layer_commit_ebx1(std::uint32_t site, std::uint32_t ret_pc) {
        this->gp[ebx] = 1u;
        auto child = [&](State &v) { dispatch(v, logic::layer_commit_target, site, false); };
        this->call(site, ret_pc, logic::layer_commit_target, child);
    }

    void call_layer_commit_ebx0(std::uint32_t site, std::uint32_t ret_pc) {
        this->gp[ebx] = this->flags.logic(0u, 4);
        auto child = [&](State &v) { dispatch(v, logic::layer_commit_target, site, false); };
        this->call(site, ret_pc, logic::layer_commit_target, child);
    }

    bool reset_ebx_and_test_flag(std::uint32_t af) {
        this->gp[ebx] = this->flags.logic(0u, 4);
        this->flags.minus(af & 0xffu, 0u, 1);
        return !this->flags.zf;
    }

    void call_flush(std::uint32_t site_a, std::uint32_t ret_a, std::uint32_t site_b, std::uint32_t ret_b) {
        auto child_a = [&](State &v) { dispatch(v, logic::flush_a_target, site_a, false); };
        this->call(site_a, ret_a, logic::flush_a_target, child_a);
        auto child_b = [&](State &v) { dispatch(v, logic::flush_b_target, site_b, false); };
        this->call(site_b, ret_b, logic::flush_b_target, child_b);
    }

    bool call_aux_layer(std::uint32_t aux_id, std::uint32_t site, std::uint32_t ret_pc) {
        this->gp[edi] = aux_id;
        auto child = [&](State &v) { dispatch(v, logic::aux_layer_target, site, false); };
        this->call(site, ret_pc, logic::aux_layer_target, child);
        const std::uint32_t al = this->gp[eax] & 0xffu;
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }

    void pop_edi_esi(std::uint32_t pc_edi, std::uint32_t pc_esi) {
        this->gp[edi] = this->pop(pc_edi);
        this->gp[esi] = this->pop(pc_esi);
    }

    void pop_ebx_ret(std::uint32_t pc_ebx, std::uint32_t pc_ret) {
        this->gp[ebx] = this->pop(pc_ebx);
        this->ret(pc_ret, 4u);
        this->publish(pc_ret);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case desc_ptr_arg:
        case active_mask_init:
        case p1_mask_load:
        case p1_mode_load:
        case p2_mask_load:
        case p2_default_target:
        case p2_mode_load:
        case p3_mask_load:
        case p3_default_target:
        case p3_mode_load:
        case p4_mask_load:
        case p4_default_target:
        case p4_mode_load:
        case p5_mask_load:
        case p5_default_target:
        case p5_mode_load:
        case p6_default_target:
        case p6_mode_load:
        case ep_inact_saved_mask:
            gp[eax] = v;
            break;
        case state_a_init:
            gp[ecx] = v;
            break;
        case desc_layer_mask:
            gp[esi] = v;
            break;
        case desc_render_layer:
            gp[edi] = v;
            break;
        case p1_flag_reload:
        case p2_flag_reload:
        case p3_enable_load:
        case p5_enable_load:
        case p6_mask_load:
            set_low_byte(gp[eax], v);
            break;
        case ep_act_saved_mask:
            gp[edx] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        logic::transparent_group::dispatch_group(memory, *this);
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x423b0u, 0x42741u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_transparent_group_detail
