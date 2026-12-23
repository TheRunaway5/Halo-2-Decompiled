#pragma once
#include "physics/runtime/native_tu15_frame_search.hpp"
// Thin ABI boundary for native TU1.5 animation mode & overlay resolver (1D46A0).
// EAX = anim_manager, ECX = out_resolved_ids, EDX = in_desired_ids;
// stack args [ESP+4..+24] = arg0, arg1, arg2, arg3, search_flags, out_anim_id (RET 24).
// Direct children (phys/ai_frame): 1D45A0 (RET 8), 1E3420 (RET 32), 1E33D0 (RET 8),
//                                  1E5810 (RET 12), 126200 (RET 0).
// Dispatched in source_ai_actor: 1E33D0 (RET 8).
// HALO2_REFERENCE_ANIMATION_MODE_RESOLVE=1 restores the translated body.
// HALO2_VERIFY_ANIMATION_MODE_RESOLVE=1 verifies native execution against it.
#include "gameplay/animation/native_tu15_animation_mode_resolve_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <atomic>
#include <cstdint>
#include <iterator>

namespace halo2::native_animation_mode_resolve_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_animation_mode_resolve;
using Access = logic::Access;
using Kept = logic::Kept;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_ANIMATION_MODE_RESOLVE");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_ANIMATION_MODE_RESOLVE");
    return value;
}

enum Branch : unsigned {
    exact_hit,
    exact_miss_no_bit1,
    fallback_action_hit,
    fallback_action_miss,
    post_action_already_found,
    wildcard_no_bit2,
    wildcard_1_hit,
    wildcard_2_hit,
    wildcard_3_hit,
    wildcard_4_hit,
    wildcard_5_hit,
    wildcard_5_miss,
    return_not_found,
    overlay_lvl1_miss,
    overlay_lvl2_miss,
    overlay_lvl3_miss,
    overlay_empty,
    overlay_entry_skip,
    overlay_entry_call,
    no_inherited_graphs,
    inherited_tag_none,
    inherited_tag_valid,
    inherited_more,
    inherited_done,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Animation mode resolve"};
    return value;
}

struct PassSpec {
    std::uint32_t k0_load_pc;
    std::uint8_t k0_reg; // 0=eax, 1=ecx, 2=edx, 0xff=imm/special
    std::uint32_t p1_sz, p1_k, p1_m, call1, ret1;
    std::uint32_t k1_load_pc;
    std::uint8_t k1_reg; // 0xff=imm
    std::uint32_t p2_sz, p2_k, p2_m, call2, ret2;
    std::uint32_t k2_load_pc;
    std::uint8_t k2_reg; // 0xff=imm
    std::uint32_t p3_sz, p3_k, p3_m, call3, ret3;
    std::uint32_t cnt1_pc;
    std::uint32_t reload_graph_pc;
    std::uint32_t arr_pc, elem_pc, b0_pc, flg_pc;
    std::uint32_t call126, ret126;
    std::uint32_t cnt2_pc;
    bool alt_reg;
};

inline constexpr PassSpec pass_specs[10]{
    // 0: Primary (c, t, m)
    {0u, 0xffu,
     0x1d488du, 0x1d488fu, 0x1d4893u, 0x1d48a0u, 0x1d48a5u,
     0x1d48a9u, 1u,
     0x1d48adu, 0x1d48afu, 0x1d48b3u, 0x1d48b4u, 0x1d48b9u,
     0x1d48bdu, 2u,
     0x1d48c1u, 0x1d48c3u, 0x1d48c7u, 0x1d48c8u, 0x1d48cdu,
     0x1d48d3u, 0x1d48dcu, 0x1d48e0u, 0x1d48e3u, 0x1d48e6u, 0x1d48f2u,
     0x1d48fbu, 0x1d4900u, 0x1d4900u, false},
    // 1: Primary (c, t, ANY)
    {0x1d4908u, 0u,
     0x1d490cu, 0x1d490eu, 0x1d490fu, 0x1d4910u, 0x1d4915u,
     0x1d4919u, 1u,
     0x1d491du, 0x1d491fu, 0x1d4923u, 0x1d4924u, 0x1d4929u,
     0u, 0xffu,
     0x1d492du, 0x1d492fu, 0x1d4937u, 0x1d4938u, 0x1d493du,
     0x1d4943u, 0x1d494cu, 0x1d4950u, 0x1d4953u, 0x1d4956u, 0x1d4962u,
     0x1d496bu, 0x1d4970u, 0x1d4970u, true},
    // 2: Primary (c, ANY, m)
    {0x1d4980u, 2u,
     0x1d4984u, 0x1d4986u, 0x1d4987u, 0x1d4988u, 0x1d498du,
     0u, 0xffu,
     0x1d4991u, 0x1d4993u, 0x1d499bu, 0x1d499cu, 0x1d49a1u,
     0x1d49a5u, 1u,
     0x1d49a9u, 0x1d49abu, 0x1d49afu, 0x1d49b0u, 0x1d49b5u,
     0x1d49bbu, 0u, 0x1d49c4u, 0x1d49c7u, 0x1d49cau, 0x1d49d6u,
     0x1d49dfu, 0x1d49e4u, 0x1d49e4u, true},
    // 3: Primary (c, ANY, ANY)
    {0x1d49f0u, 2u,
     0x1d49f4u, 0x1d49f6u, 0x1d49f7u, 0x1d49f8u, 0x1d49fdu,
     0u, 0xffu,
     0x1d4a01u, 0x1d4a03u, 0x1d4a0bu, 0x1d4a0cu, 0x1d4a11u,
     0u, 0xffu,
     0x1d4a15u, 0x1d4a17u, 0x1d4a1fu, 0x1d4a20u, 0x1d4a25u,
     0x1d4a2bu, 0u, 0x1d4a34u, 0x1d4a37u, 0x1d4a3au, 0x1d4a46u,
     0x1d4a4fu, 0x1d4a54u, 0x1d4a54u, false},
    // 4: Primary (ANY, ANY, ANY)
    {0u, 0xffu,
     0x1d4a60u, 0x1d4a62u, 0x1d4a67u, 0x1d4a68u, 0x1d4a6du,
     0u, 0xffu,
     0x1d4a71u, 0x1d4a73u, 0x1d4a7bu, 0x1d4a7cu, 0x1d4a81u,
     0u, 0xffu,
     0x1d4a85u, 0x1d4a87u, 0x1d4a8fu, 0x1d4a90u, 0x1d4a95u,
     0x1d4a9bu, 0u, 0x1d4aa4u, 0x1d4aa7u, 0x1d4aaau, 0x1d4ab6u,
     0x1d4abfu, 0x1d4ac4u, 0x1d4ac4u, false},
    // 5: Inherited (c, t, m)
    {0x1d4b1bu, 2u,
     0x1d4b1fu, 0x1d4b21u, 0x1d4b25u, 0x1d4b26u, 0x1d4b2bu,
     0x1d4b2fu, 1u,
     0x1d4b33u, 0x1d4b35u, 0x1d4b39u, 0x1d4b3au, 0x1d4b3fu,
     0x1d4b43u, 2u,
     0x1d4b47u, 0x1d4b49u, 0x1d4b4du, 0x1d4b4eu, 0x1d4b53u,
     0x1d4b59u, 0u, 0x1d4b62u, 0x1d4b65u, 0x1d4b68u, 0x1d4b74u,
     0x1d4b7du, 0x1d4b82u, 0x1d4b82u, false},
    // 6: Inherited (c, t, ANY)
    {0x1d4b90u, 0u,
     0x1d4b94u, 0x1d4b96u, 0x1d4b97u, 0x1d4b98u, 0x1d4b9du,
     0x1d4ba1u, 1u,
     0x1d4ba5u, 0x1d4ba7u, 0x1d4babu, 0x1d4bacu, 0x1d4bb1u,
     0u, 0xffu,
     0x1d4bb5u, 0x1d4bb7u, 0x1d4bbfu, 0x1d4bc0u, 0x1d4bc5u,
     0x1d4bcbu, 0u, 0x1d4bd4u, 0x1d4bd7u, 0x1d4bdau, 0x1d4be6u,
     0x1d4befu, 0x1d4bf4u, 0x1d4bf4u, true},
    // 7: Inherited (c, ANY, m)
    {0x1d4c00u, 2u,
     0x1d4c04u, 0x1d4c06u, 0x1d4c07u, 0x1d4c08u, 0x1d4c0du,
     0u, 0xffu,
     0x1d4c11u, 0x1d4c13u, 0x1d4c1bu, 0x1d4c1cu, 0x1d4c21u,
     0x1d4c25u, 1u,
     0x1d4c29u, 0x1d4c2bu, 0x1d4c2fu, 0x1d4c30u, 0x1d4c35u,
     0x1d4c3bu, 0u, 0x1d4c44u, 0x1d4c47u, 0x1d4c4au, 0x1d4c56u,
     0x1d4c5fu, 0x1d4c64u, 0x1d4c64u, true},
    // 8: Inherited (c, ANY, ANY)
    {0x1d4c70u, 2u,
     0x1d4c74u, 0x1d4c76u, 0x1d4c77u, 0x1d4c78u, 0x1d4c7du,
     0u, 0xffu,
     0x1d4c81u, 0x1d4c83u, 0x1d4c8bu, 0x1d4c8cu, 0x1d4c91u,
     0u, 0xffu,
     0x1d4c95u, 0x1d4c97u, 0x1d4c9fu, 0x1d4ca0u, 0x1d4ca5u,
     0x1d4cabu, 0u, 0x1d4cb4u, 0x1d4cb7u, 0x1d4cbau, 0x1d4cc6u,
     0x1d4ccfu, 0x1d4cd4u, 0x1d4cd4u, false},
    // 9: Inherited (ANY, ANY, ANY)
    {0u, 0xffu,
     0x1d4ce0u, 0x1d4ce2u, 0x1d4ce7u, 0x1d4ce8u, 0x1d4cedu,
     0u, 0xffu,
     0x1d4cf1u, 0x1d4cf3u, 0x1d4cfbu, 0x1d4cfcu, 0x1d4d01u,
     0u, 0xffu,
     0x1d4d05u, 0x1d4d07u, 0x1d4d0fu, 0x1d4d10u, 0x1d4d15u,
     0x1d4d1bu, 0u, 0x1d4d24u, 0x1d4d27u, 0x1d4d2au, 0x1d4d36u,
     0x1d4d3fu, 0x1d4d44u, 0x1d4d44u, false},
};

inline constexpr std::uint32_t sites[]{
    0x1d46a9u, 0x1d46b4u, 0x1d46bdu, 0x1d46c1u, 0x1d46c6u, 0x1d46cau, 0x1d46ceu, 0x1d46d3u,
    0x1d46d7u, 0x1d46e3u, 0x1d46e7u, 0x1d46e9u, 0x1d46ecu, 0x1d46efu, 0x1d46f2u, 0x1d46f5u,
    0x1d46f8u, 0x1d46fbu, 0x1d46feu, 0x1d4701u, 0x1d470eu, 0x1d4713u, 0x1d4721u, 0x1d4723u,
    0x1d4727u, 0x1d4729u, 0x1d4730u, 0x1d473au, 0x1d4741u, 0x1d4744u, 0x1d4747u, 0x1d474eu,
    0x1d4763u, 0x1d4765u, 0x1d4769u, 0x1d476bu, 0x1d4772u, 0x1d4779u, 0x1d477eu, 0x1d4782u,
    0x1d478du, 0x1d4798u, 0x1d479bu, 0x1d479eu, 0x1d47a1u, 0x1d47a5u, 0x1d47aau, 0x1d47b9u,
    0x1d47c3u, 0x1d47c7u, 0x1d47dcu, 0x1d47e1u, 0x1d47edu, 0x1d47f2u, 0x1d4806u, 0x1d480bu,
    0x1d4815u, 0x1d482eu, 0x1d4833u, 0x1d4839u, 0x1d485cu, 0x1d4861u, 0x1d4867u, 0x1d486du,
    0x1d4876u, 0x1d4882u, 0x1d4884u, 0x1d4886u, 0x1d488au, 0x1d4894u, 0x1d4898u, 0x1d489cu,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0x1d497au,
    0x1d4ad0u, 0x1d4ad7u, 0x1d4ae1u, 0x1d4ae7u, 0x1d4af0u, 0x1d4afau, 0x1d4afdu, 0x1d4b01u,
    0x1d4b09u, 0x1d4b17u, 0x1d4d50u, 0x1d4d54u, 0x1d4d58u, 0x1d4d5cu, 0x1d4d65u, 0x1d4d69u,
    0x1d4d73u,
};
static_assert(std::size(sites) == unsigned(Access::count));

template<class State, class Call1E33D0, class Direct>
struct Adapter : Port<State> {
    Call1E33D0 &call_1e33d0_fn;
    Direct &direct;
    unsigned active_pass = 0u;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Call1E33D0 &c33, Direct &dir)
        : Port<State>(state, cursor, trace, {}), call_1e33d0_fn(c33), direct(dir) {}

    std::uint32_t instruction(Access access, std::uint32_t) const {
        const auto &ps = pass_specs[active_pass];
        using enum Access;
        switch (access) {
        case pass_load_k0: return ps.k0_load_pc;
        case pass_load_k1: return ps.k1_load_pc;
        case pass_load_k2: return ps.k2_load_pc;
        case pass_cnt_1: return ps.cnt1_pc;
        case pass_reload_graph: return ps.reload_graph_pc;
        case pass_arr_ptr: return ps.arr_pc;
        case pass_arr_elem: return ps.elem_pc;
        case pass_graph_b0: return ps.b0_pc;
        case pass_anim_flag: return ps.flg_pc;
        case pass_cnt_2: return ps.cnt2_pc;
        default: return sites[unsigned(access)];
        }
    }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        const auto &ps = pass_specs[active_pass];
        using enum Access;
        switch (access) {
        case arg0_param:
        case copy_in_3:
        case exact_in_0:
        case exact_in_3:
        case arg5_out_id_1:
        case fb_in_1:
        case reload_graph_fb:
        case arg5_out_id_2:
        case wc_in_2:
        case load_wc_type_2:
        case p0_out_type:
        case pass_cnt_1:
        case pass_arr_elem:
        case pass_cnt_2:
        case inh_count_init:
        case inh_data_ptr:
        case inh_tag_datum:
        case reload_graph_inh_step:
        case inh_count_step: gp[eax] = value; break;
        case mgr_graph_datum:
        case graph_def_ptr:
        case arg1_param:
        case exact_in_2:
        case exact_res_word:
        case fb_in_0:
        case fb_res_word:
        case wc_in_1:
        case reload_graph_wc1:
        case reload_graph_wc2:
        case load_wc_mode_3:
        case reload_graph_wc3:
        case load_inh_idx_1:
        case tags_base_inh:
        case load_inh_idx_step: gp[ecx] = value; break;
        case tags_base_1:
        case arg3_param:
        case arg2_param:
        case copy_in_0:
        case copy_in_1:
        case copy_in_2:
        case exact_in_1:
        case reload_graph_exact:
        case fb_in_2:
        case arg5_out_id_3:
        case p0_out_mode: gp[edx] = value; break;
        case p0_graph_def:
        case inh_graph_ptr: gp[ebx] = value; break;
        case pass_reload_graph:
        case pass_reload_graph_early:
        case reload_graph_inh_loop: gp[ebp] = value; break;
        case wc_in_0:
        case reload_graph_wc4:
        case load_inh_off_step: gp[esi] = value; break;
        case p0_out_class: gp[edi] = value; break;
        case load_found_check:
        case load_found_ret: set_low_byte(gp[eax], value); break;
        case pass_load_k0: gp[ps.k0_reg] = value; break;
        case pass_load_k1: gp[ps.k1_reg] = value; break;
        case pass_load_k2: gp[ps.k2_reg] = value; break;
        case pass_arr_ptr: gp[ps.alt_reg ? edx : eax] = value; break;
        case pass_graph_b0: gp[ps.alt_reg ? ecx : edx] = value; break;
        case pass_anim_flag: set_low_byte(gp[ecx], value); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t read4(Access access, std::uint32_t addr) { return Memory<Adapter>{*this}.load32(access, addr); }
    std::uint32_t read2(Access access, std::uint32_t addr) { return Memory<Adapter>{*this}.load16(access, addr); }
    std::uint32_t read1(Access access, std::uint32_t addr) { return Memory<Adapter>{*this}.load8(access, addr); }
    void write4(Access access, std::uint32_t addr, std::uint32_t val) { Memory<Adapter>{*this}.store32(access, addr, val); }
    void write1(Access access, std::uint32_t addr, std::uint32_t val) { Memory<Adapter>{*this}.store8(access, addr, val); }

    std::uint32_t slot(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t gp_esi() const { return this->gp[esi]; }

    void refresh(Kept &kept) {
        auto &gp = this->gp;
        kept.out_ids = gp[edi];
        kept.in_ids = gp[esi];
        kept.out_type = gp[ebx];
        kept.out_mode = gp[ebp];
    }

    void prologue(Kept &kept, std::uint32_t &mgr) {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], 0xcu, 4);
        this->push(0x1d46a3u, gp[ebx]);
        this->push(0x1d46a4u, gp[ebp]);
        this->push(0x1d46a5u, gp[esi]);
        this->push(0x1d46a6u, gp[edi]);
        gp[edi] = gp[ecx];
        kept.out_ids = gp[edi];
        mgr = gp[eax];
    }

    std::uint32_t mask_ecx_and_save_esi(std::uint32_t g_datum, Kept &kept) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(g_datum & logic::handle_mask, 4);
        gp[esi] = gp[edx];
        kept.in_ids = gp[esi];
        return gp[ecx];
    }
    std::uint32_t shift_ecx_4(std::uint32_t v) { return this->gp[ecx] = this->flags.shift(v, 4u, 4); }

    void init_via_1d45a0(std::uint32_t mgr, std::uint32_t graph_def, Kept &kept) {
        const std::uint32_t a3 = this->read4(Access::arg3_param, this->slot(0x2cu));
        this->push(0x1d46c5u, a3);
        (void)this->read4(Access::arg2_param, this->slot(0x2cu));
        this->write4(Access::save_graph_def, this->slot(0x18u), graph_def);
        (void)this->read4(Access::arg1_param, this->slot(0x28u));
        this->push(0x1d46d2u, mgr);
        (void)this->read4(Access::arg0_param, this->slot(0x28u));
        this->write1(Access::init_found_flag, this->slot(0x1bu), 0u);
        this->call(0x1d46dcu, 0x1d46e1u, 0x1d45a0u, [&](State &v) { direct(v, 0x1d45a0u); });
        refresh(kept);
    }

    void prep_copy_ids(Kept &kept) {
        this->gp[eax] = kept.in_ids;
        this->gp[ecx] = kept.out_ids;
    }

    std::uint32_t call_1e3420_exact(Kept &kept) {
        auto &gp = this->gp;
        const std::uint32_t in2 = this->read4(Access::exact_in_2, kept.in_ids + 8u);
        const std::uint32_t in1 = this->read4(Access::exact_in_1, kept.in_ids + 4u);
        const std::uint32_t in0 = this->read4(Access::exact_in_0, kept.in_ids);
        gp[ebp] = kept.out_ids + 8u;
        kept.out_mode = gp[ebp];
        this->push(0x1d4706u, gp[ebp]);
        gp[ebx] = kept.out_ids + 4u;
        kept.out_type = gp[ebx];
        this->push(0x1d470au, gp[ebx]);
        this->push(0x1d470bu, kept.out_ids);
        this->push(0x1d470cu, in2);
        this->push(0x1d470du, in1);
        const std::uint32_t gdef = this->read4(Access::reload_graph_exact, this->slot(0x28u));
        this->push(0x1d4712u, in0);
        (void)this->read4(Access::exact_in_3, kept.in_ids + 0xcu);
        gp[ecx] = this->slot(0x38u);
        this->push(0x1d471au, gp[ecx]);
        this->push(0x1d471bu, gdef);
        this->call(0x1d471cu, 0x1d4721u, 0x1e3420u, [&](State &v) { direct(v, 0x1e3420u); });
        refresh(kept);
        return gp[eax];
    }

    std::uint32_t call_1e3420_fallback(Kept &kept) {
        auto &gp = this->gp;
        const std::uint32_t in2 = this->read4(Access::fb_in_2, kept.in_ids + 8u);
        const std::uint32_t in1 = this->read4(Access::fb_in_1, kept.in_ids + 4u);
        const std::uint32_t in0 = this->read4(Access::fb_in_0, kept.in_ids);
        this->push(0x1d4749u, kept.out_mode);
        this->push(0x1d474au, kept.out_type);
        this->push(0x1d474bu, kept.out_ids);
        this->push(0x1d474cu, in2);
        this->push(0x1d474du, in1);
        const std::uint32_t gdef = this->read4(Access::reload_graph_fb, this->slot(0x28u));
        this->push(0x1d4752u, in0);
        gp[edx] = this->slot(0x30u);
        this->push(0x1d4757u, gp[edx]);
        this->push(0x1d4758u, gdef);
        gp[eax] = logic::fallback_action_id;
        this->call(0x1d475eu, 0x1d4763u, 0x1e3420u, [&](State &v) { direct(v, 0x1e3420u); });
        refresh(kept);
        return gp[eax];
    }

    std::uint32_t call_1e33d0_step1(Kept &kept) {
        auto &gp = this->gp;
        const std::uint32_t in2 = this->read4(Access::wc_in_2, kept.in_ids + 8u);
        const std::uint32_t in1 = this->read4(Access::wc_in_1, kept.in_ids + 4u);
        const std::uint32_t in0 = this->read4(Access::wc_in_0, kept.in_ids);
        this->push(0x1d47a0u, in2);
        this->write4(Access::save_wc_mode, this->slot(0x34u), in2);
        this->write4(Access::save_wc_type, this->slot(0x38u), in1);
        this->push(0x1d47a9u, in1);
        (void)this->read4(Access::reload_graph_wc1, this->slot(0x1cu));
        gp[eax] = in0;
        this->call_routed(call_1e33d0_fn, 0x1d47b0u, 0x1d47b5u, 0x1e33d0u);
        refresh(kept);
        return gp[eax];
    }
    std::uint32_t call_1e33d0_step2(Kept &kept) {
        auto &gp = this->gp;
        const std::uint32_t in1 = this->read4(Access::load_wc_type_2, this->slot(0x34u));
        (void)this->read4(Access::reload_graph_wc2, this->slot(0x14u));
        this->push(0x1d47cbu, logic::wildcard_id);
        this->push(0x1d47d0u, in1);
        gp[eax] = kept.in_ids;
        this->call_routed(call_1e33d0_fn, 0x1d47d3u, 0x1d47d8u, 0x1e33d0u);
        refresh(kept);
        return gp[eax];
    }
    std::uint32_t call_1e33d0_step3(Kept &kept) {
        auto &gp = this->gp;
        const std::uint32_t in2 = this->read4(Access::load_wc_mode_3, this->slot(0x30u));
        this->push(0x1d47f1u, in2);
        (void)this->read4(Access::reload_graph_wc3, this->slot(0x18u));
        this->push(0x1d47f6u, logic::wildcard_id);
        gp[eax] = kept.in_ids;
        this->call_routed(call_1e33d0_fn, 0x1d47fdu, 0x1d4802u, 0x1e33d0u);
        refresh(kept);
        return gp[eax];
    }
    std::uint32_t call_1e33d0_step4(Kept &kept) {
        auto &gp = this->gp;
        gp[eax] = kept.in_ids;
        const std::uint32_t gdef = this->read4(Access::reload_graph_wc4, this->slot(0x14u));
        this->push(0x1d4819u, logic::wildcard_id);
        this->push(0x1d481eu, logic::wildcard_id);
        gp[ecx] = gdef;
        this->call_routed(call_1e33d0_fn, 0x1d4825u, 0x1d482au, 0x1e33d0u);
        refresh(kept);
        return gp[eax];
    }
    std::uint32_t call_1e33d0_step5(Kept &kept) {
        auto &gp = this->gp;
        this->push(0x1d4842u, logic::wildcard_id);
        this->push(0x1d4847u, logic::wildcard_id);
        gp[eax] = logic::wildcard_id;
        gp[ecx] = kept.in_ids;
        this->call_routed(call_1e33d0_fn, 0x1d4853u, 0x1d4858u, 0x1e33d0u);
        refresh(kept);
        return gp[eax];
    }

    void begin_pass(unsigned pass) { active_pass = pass; }

    std::uint32_t call_pass_lvl1(unsigned pass, std::uint32_t modes_ptr, Kept &kept) {
        auto &gp = this->gp;
        const auto &ps = pass_specs[pass];
        if (pass == 0u) {
            const std::uint32_t t_val = this->read4(Access::p0_out_type, kept.out_type);
            const std::uint32_t c_val = this->read4(Access::p0_out_class, kept.out_ids);
            const std::uint32_t gdef = this->read4(Access::p0_graph_def, this->slot(0x14u));
            const std::uint32_t m_val = this->read4(Access::p0_out_mode, kept.out_mode);
            auto entry = gp;
            entry[ebx] = gdef + 0x34u;
            // These three caller locals were saved after reserving 12 argument bytes.
            if (native_frame_search::lookup(*this, entry, {entry[ebx], c_val, 20, ps.ret1},
                    {this->slot(0x2cu), 3, {m_val, t_val, c_val}})) {
                kept.modes = gp[ebx];
                return gp[eax];
            }
            this->push(ps.p1_sz, 0x14u);
            this->push(ps.p1_k, c_val);
            gp[ebx] = this->flags.plus(gdef, 0x34u, 4);
            kept.modes = gp[ebx];
            this->push(ps.p1_m, gp[ebx]);
            this->write4(Access::p0_save_mode, this->slot(0x38u), m_val);
            this->write4(Access::p0_save_type, this->slot(0x3cu), t_val);
            this->write4(Access::p0_save_class, this->slot(0x40u), c_val);
            this->call(ps.call1, ps.ret1, 0x1e5810u, [&](State &v) { direct(v, 0x1e5810u); });
            return gp[eax];
        }
        const std::uint32_t k0 = (ps.k0_reg != 0xffu)
            ? this->read4(Access::pass_load_k0, this->slot(0x34u))
            : logic::wildcard_id;
        auto entry = gp;
        if (pass == 5u) entry[ebp] = modes_ptr = gp[ebx] + 0x34u;
        if (native_frame_search::lookup(*this, entry, {modes_ptr, k0, 20, ps.ret1})) {
            if (pass == 5u) kept.modes = modes_ptr;
            return gp[eax];
        }
        this->push(ps.p1_sz, 0x14u);
        this->push(ps.p1_k, k0);
        if (pass == 5u) {
            gp[ebp] = gp[ebx] + 0x34u;
            modes_ptr = gp[ebp];
            kept.modes = modes_ptr;
        }
        this->push(ps.p1_m, modes_ptr);
        this->call(ps.call1, ps.ret1, 0x1e5810u, [&](State &v) { direct(v, 0x1e5810u); });
        return gp[eax];
    }

    std::uint32_t call_pass_lvl2(unsigned pass, std::uint32_t lvl1, Kept &) {
        auto &gp = this->gp;
        const auto &ps = pass_specs[pass];
        const std::uint32_t k1 = (ps.k1_reg != 0xffu)
            ? this->read4(Access::pass_load_k1, this->slot(0x30u))
            : logic::wildcard_id;
        if (!native_frame_search::lookup(*this, gp, {lvl1 + 4u, k1, 20, ps.ret2})) {
            this->push(ps.p2_sz, 0x14u);
            this->push(ps.p2_k, k1);
            gp[eax] = this->flags.plus(lvl1, 4u, 4);
            this->push(ps.p2_m, gp[eax]);
            this->call(ps.call2, ps.ret2, 0x1e5810u, [&](State &v) { direct(v, 0x1e5810u); });
        }
        return gp[eax];
    }

    std::uint32_t call_pass_lvl3(unsigned pass, std::uint32_t lvl2, Kept &) {
        auto &gp = this->gp;
        const auto &ps = pass_specs[pass];
        const std::uint32_t k2 = (ps.k2_reg != 0xffu)
            ? this->read4(Access::pass_load_k2, this->slot(0x2cu))
            : logic::wildcard_id;
        if (!native_frame_search::lookup(*this, gp, {lvl2 + 4u, k2, 52, ps.ret3})) {
            this->push(ps.p3_sz, 0x34u);
            this->push(ps.p3_k, k2);
            gp[eax] = this->flags.plus(lvl2, 4u, 4);
            this->push(ps.p3_m, gp[eax]);
            this->call(ps.call3, ps.ret3, 0x1e5810u, [&](State &v) { direct(v, 0x1e5810u); });
        }
        gp[esi] = gp[eax];
        return gp[esi];
    }

    bool zero_edi_and_test_gt0(std::uint32_t cnt) {
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        this->flags.logic(cnt & cnt, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }

    std::uint32_t compute_anim_entry(unsigned pass, std::uint32_t b0_base, std::uint32_t anim_idx) {
        auto &gp = this->gp;
        if (pass_specs[pass].alt_reg) {
            gp[eax] = anim_idx + anim_idx * 4u;
            gp[eax] = b0_base + gp[eax] * 4u;
        } else {
            gp[ecx] = anim_idx + anim_idx * 4u;
            gp[eax] = b0_base + gp[ecx] * 4u;
        }
        return gp[eax];
    }

    void call_126200(unsigned pass, Kept &) {
        const auto &ps = pass_specs[pass];
        set_low_byte(this->gp[ecx], 1u);
        this->call(ps.call126, ps.ret126, 0x126200u, [&](State &v) { direct(v, 0x126200u); });
    }

    std::uint32_t inc_edi_cmp(std::uint32_t idx, std::uint32_t lim) {
        auto &gp = this->gp;
        gp[edi] = this->flags.increment(idx, 4, false);
        this->flags.minus(gp[edi], lim, 4);
        return gp[edi];
    }

    bool zero_ecx_and_test_gt0(std::uint32_t cnt) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->flags.minus(cnt, this->gp[ecx], 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    bool zero_ebx_and_cmp_lt(std::uint32_t idx, std::uint32_t cnt) {
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->flags.minus(idx, cnt, 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t add_eax(std::uint32_t a, std::uint32_t b) { return this->gp[eax] = this->flags.plus(a, b, 4); }
    std::uint32_t mask_and_shift_eax_4(std::uint32_t v) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(v & logic::handle_mask, 4);
        gp[eax] = this->flags.shift(gp[eax], 4u, 4);
        return gp[eax];
    }
    std::uint32_t step_inh_loop(std::uint32_t idx, std::uint32_t off, std::uint32_t cnt) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.increment(idx, 4, false);
        gp[esi] = this->flags.plus(off, logic::inherit_stride, 4);
        this->flags.minus(gp[ecx], cnt, 4);
        return gp[ecx];
    }

    bool is_none16(std::uint32_t v) {
        this->flags.minus(v & 0xffffu, logic::none16, 2);
        return this->flags.zf;
    }
    bool is_none(std::uint32_t v) {
        this->flags.minus(v, logic::none, 4);
        return this->flags.zf;
    }
    bool test_bit1_byte(std::uint32_t b) {
        this->flags.logic(b & 2u, 1);
        return !this->flags.zf;
    }
    bool test_bit2_byte(std::uint32_t b) {
        this->flags.logic(b & 4u, 1);
        return !this->flags.zf;
    }
    bool test_dword_nz(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    bool test_byte_nz(std::uint32_t v) {
        this->flags.logic((v & 0xffu) & (v & 0xffu), 1);
        return !this->flags.zf;
    }
    bool signed_lt_flag() const { return this->flags.sf != this->flags.of; }

    void epilogue(std::uint32_t) {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x1d4d77u);
        gp[esi] = this->pop(0x1d4d78u);
        gp[ebp] = this->pop(0x1d4d79u);
        gp[ebx] = this->pop(0x1d4d7au);
        gp[esp] = this->flags.plus(gp[esp], 0xcu, 4);
        this->ret(0x1d4d7eu, 24u);
        this->publish(0x1d4d7eu);
    }

    void hit_exact_hit() { this->reached(exact_hit); }
    void hit_exact_miss_no_bit1() { this->reached(exact_miss_no_bit1); }
    void hit_fallback_action_hit() { this->reached(fallback_action_hit); }
    void hit_fallback_action_miss() { this->reached(fallback_action_miss); }
    void hit_post_action_already_found() { this->reached(post_action_already_found); }
    void hit_wildcard_no_bit2() { this->reached(wildcard_no_bit2); }
    void hit_wildcard_1_hit() { this->reached(wildcard_1_hit); }
    void hit_wildcard_2_hit() { this->reached(wildcard_2_hit); }
    void hit_wildcard_3_hit() { this->reached(wildcard_3_hit); }
    void hit_wildcard_4_hit() { this->reached(wildcard_4_hit); }
    void hit_wildcard_5_hit() { this->reached(wildcard_5_hit); }
    void hit_wildcard_5_miss() { this->reached(wildcard_5_miss); }
    void hit_return_not_found() { this->reached(return_not_found); }
    void hit_overlay_lvl1_miss() { this->reached(overlay_lvl1_miss); }
    void hit_overlay_lvl2_miss() { this->reached(overlay_lvl2_miss); }
    void hit_overlay_lvl3_miss() { this->reached(overlay_lvl3_miss); }
    void hit_overlay_empty() { this->reached(overlay_empty); }
    void hit_overlay_entry_skip() { this->reached(overlay_entry_skip); }
    void hit_overlay_entry_call() { this->reached(overlay_entry_call); }
    void hit_no_inherited_graphs() { this->reached(no_inherited_graphs); }
    void hit_inherited_tag_none() { this->reached(inherited_tag_none); }
    void hit_inherited_tag_valid() { this->reached(inherited_tag_valid); }
    void hit_inherited_more() { this->reached(inherited_more); }
    void hit_inherited_done() { this->reached(inherited_done); }

    void run() { logic::resolve_animation_mode(*this); }
};

template<class State, class Reference, class Call1E33D0, class Direct>
bool bridge(State &s, Reference reference, Call1E33D0 call_1e33d0, Direct direct) {
    return run_owner(s, 0x1d46a0u, 0x1d4d7eu, reference_mode(), verify_mode(),
                     coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
                         return Adapter<State, Call1E33D0, Direct>{v, cursor, trace, call_1e33d0, direct};
                     });
}

} // namespace halo2::native_animation_mode_resolve_detail
