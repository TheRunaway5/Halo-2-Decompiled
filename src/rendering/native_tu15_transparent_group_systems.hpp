#pragma once
// Native TU1.5 transparent render group dispatcher, entered at 423B0
// (source_transparent_group_tu15_generated.cpp): saves active transparent layer
// state (0x4CE26C/0x4CE270 -> 0x4CE274/0x4CE278), collects transparent geometry
// via 352D0 and 44C80, dispatches the six bit-gated render-layer passes (layers
// 1, 3, 8, 7, 2, 0x10) plus two auxiliary passes (44360 with EDI = 0x0F, 0x15),
// invoking 14BA0/14B40/15660/15350/44540/445C0 as configured, and restores
// 0x4CE270/0x4CE274 on exit.
//
//   transparent_group::dispatch_group   423B0([ESP+4] = group_desc_ptr, RET 4) -> void
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_transparent_group {
using native_object_update::at;

inline constexpr std::uint32_t render_layer_type_global = 0x473690u;
inline constexpr std::uint32_t render_layer_param_global = 0x473694u;
inline constexpr std::uint32_t render_layer_ctx_global = 0x473698u;
inline constexpr std::uint32_t render_mode_global = 0x4920b8u;
inline constexpr std::uint32_t active_target_global = 0x4920d4u;
inline constexpr std::uint32_t default_target_global = 0x4920d8u;
inline constexpr std::uint32_t pass1_guard_a_global = 0x492295u;
inline constexpr std::uint32_t pass1_guard_b_global = 0x492296u;
inline constexpr std::uint32_t pass3_enable_global = 0x4c6842u;
inline constexpr std::uint32_t pass5_enable_global = 0x4c6843u;
inline constexpr std::uint32_t layer_context_addr = 0x4ce268u;
inline constexpr std::uint32_t group_state_a_global = 0x4ce26cu;
inline constexpr std::uint32_t active_mask_global = 0x4ce270u;
inline constexpr std::uint32_t active_mask_byte2_global = 0x4ce272u;
inline constexpr std::uint32_t saved_state_a_global = 0x4ce274u;
inline constexpr std::uint32_t saved_mask_global = 0x4ce278u;

inline constexpr std::uint32_t group_layer_mask_or = 0xffffffcfu;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t mode_range_lo = 0x4u;
inline constexpr std::uint32_t mode_range_hi = 0x7u;
inline constexpr std::uint32_t aux_pass7_id = 0xfu;
inline constexpr std::uint32_t aux_pass8_id = 0x15u;

inline constexpr std::uint32_t begin_pass_target = 0x352d0u;
inline constexpr std::uint32_t collect_target = 0x44c80u;
inline constexpr std::uint32_t layer_begin_target = 0x14ba0u;
inline constexpr std::uint32_t layer_clear_target = 0x14b40u;
inline constexpr std::uint32_t layer_mode_target = 0x15660u;
inline constexpr std::uint32_t layer_commit_target = 0x15350u;
inline constexpr std::uint32_t flush_a_target = 0x44540u;
inline constexpr std::uint32_t flush_b_target = 0x445c0u;
inline constexpr std::uint32_t aux_layer_target = 0x44360u;

struct GroupDescLayout {
    std::uint32_t render_layer;
    std::uint32_t layer_mask;
};
static_assert(offsetof(GroupDescLayout, render_layer) == 0x0u);
static_assert(offsetof(GroupDescLayout, layer_mask) == 0x4u);

namespace transparent_group {
enum class Access {
    desc_ptr_arg,
    state_a_init,
    desc_layer_mask,
    desc_render_layer,
    active_mask_init,
    save_mask_init,
    clear_mask_init,
    save_state_a_init,
    // Pass 1 (bit 1, layer 1)
    p1_mask_load, p1_flag_store, p1_type_store, p1_param_store, p1_ctx_store, p1_target_store,
    p1_guard_a, p1_guard_b, p1_mode_load, p1_type_clear, p1_flag_reload,
    // Pass 2 (bit 3, layer 3)
    p2_mask_load, p2_flag_store, p2_default_target, p2_target_store, p2_type_store, p2_param_store, p2_ctx_store,
    p2_mode_load, p2_flag_set_hi, p2_flag_set_lo, p2_type_clear, p2_flag_reload,
    // Pass 3 (bit 8, layer 8)
    p3_mask_load, p3_flag_store, p3_enable_load, p3_enable_store, p3_default_target, p3_target_store,
    p3_type_store, p3_param_store, p3_ctx_store, p3_mode_load, p3_type_clear, p3_flag_reload,
    // Pass 4 (bit 7, layer 7)
    p4_mask_load, p4_flag_store, p4_default_target, p4_target_store,
    p4_type_store, p4_param_store, p4_ctx_store, p4_mode_load, p4_type_clear, p4_flag_reload,
    // Pass 5 (bit 2, layer 2)
    p5_mask_load, p5_flag_store, p5_enable_load, p5_enable_store, p5_default_target, p5_target_store,
    p5_type_store, p5_param_store, p5_ctx_store, p5_mode_load, p5_type_clear, p5_flag_reload,
    // Pass 6 (byte +2 bit 0, layer 0x10)
    p6_mask_load, p6_flag_store, p6_default_target, p6_target_store,
    p6_type_store, p6_param_store, p6_ctx_store, p6_mode_load, p6_flag_set, p6_type_clear, p6_flag_reload,
    // Epilogue active (pass 8 true) and inactive (pass 8 false)
    ep_act_saved_mask, ep_act_clear_state_a, ep_act_restore_mask,
    ep_inact_saved_mask, ep_inact_clear_state_a, ep_inact_restore_mask,
};

template<class Memory, class Frame>
void dispatch_group(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t desc = memory.load32(desc_ptr_arg, frame.desc_arg_addr());
    const std::uint32_t saved_a = memory.load32(state_a_init, group_state_a_global);
    frame.push_ebx_esi();
    const std::uint32_t raw_mask = memory.load32(desc_layer_mask, at(desc, offsetof(GroupDescLayout, layer_mask)));
    frame.push_edi();
    const std::uint32_t render_layer = memory.load32(desc_render_layer, at(desc, offsetof(GroupDescLayout, render_layer)));
    const std::uint32_t saved_mask = memory.load32(active_mask_init, active_mask_global);
    const std::uint32_t eff_mask = frame.prepare_begin_pass(raw_mask);
    memory.store32(save_mask_init, saved_mask_global, saved_mask);
    memory.store32(clear_mask_init, active_mask_global, 0u);
    memory.store32(save_state_a_init, saved_state_a_global, saved_a);
    frame.call_begin_pass();
    frame.call_collect(render_layer, eff_mask);

    // Pass 1: bit 1 -> layer 1
    {
        const std::uint32_t m = memory.load32(p1_mask_load, active_mask_global);
        const std::uint32_t bit = frame.extract_mask_bit(m, 1u);
        memory.store8(p1_flag_store, frame.active_flag_slot(), bit);
        frame.set_esi_layer_ctx();
        if (bit != 0u) {
            frame.mark_p1_active();
            frame.p1_setup_before_stores();
            memory.store32(p1_type_store, render_layer_type_global, 1u);
            memory.store32(p1_param_store, render_layer_param_global, 0u);
            memory.store32(p1_ctx_store, render_layer_ctx_global, layer_context_addr);
            memory.store32(p1_target_store, active_target_global, 1u);
            frame.call_layer_begin(0x4242fu, 0x42434u);
            const std::uint32_t ga = memory.load8(p1_guard_a, pass1_guard_a_global);
            if (frame.cmp_byte_zero(ga)) {
                const std::uint32_t gb = memory.load8(p1_guard_b, pass1_guard_b_global);
                if (frame.cmp_byte_zero(gb)) {
                    frame.mark_p1_clear_called();
                    frame.call_layer_clear();
                } else {
                    frame.mark_p1_skip_guard_b();
                }
            } else {
                frame.mark_p1_skip_guard_a();
            }
            const std::uint32_t mode = memory.load32(p1_mode_load, render_mode_global);
            if (frame.mode_outside_4_to_7(mode)) {
                frame.mark_p1_mode_out();
                frame.call_layer_mode_one(0x42465u, 0x4246au);
            } else {
                frame.mark_p1_mode_in();
                frame.call_layer_mode_zero(0x4246eu, 0x42473u);
            }
        } else {
            frame.mark_p1_inactive();
            memory.store32(p1_type_clear, render_layer_type_global, 0u);
        }
        frame.call_layer_commit_ebx1(0x42480u, 0x42485u);
        const std::uint32_t af = memory.load8(p1_flag_reload, frame.active_flag_slot());
        if (frame.reset_ebx_and_test_flag(af)) {
            frame.call_flush(0x4248fu, 0x42494u, 0x42494u, 0x42499u);
        }
    }

    // Pass 2: bit 3 -> layer 3
    {
        const std::uint32_t m = memory.load32(p2_mask_load, active_mask_global);
        const std::uint32_t bit = frame.extract_mask_bit(m, 3u);
        memory.store8(p2_flag_store, frame.active_flag_slot(), bit);
        if (bit != 0u) {
            frame.mark_p2_active();
            const std::uint32_t def_t = memory.load32(p2_default_target, default_target_global);
            frame.push_zero(0x424aeu);
            memory.store32(p2_target_store, active_target_global, def_t);
            frame.push_target_set_al1(0x424b4u, def_t);
            memory.store32(p2_type_store, render_layer_type_global, 3u);
            memory.store32(p2_param_store, render_layer_param_global, 0u);
            memory.store32(p2_ctx_store, render_layer_ctx_global, layer_context_addr);
            frame.call_layer_begin(0x424cdu, 0x424d2u);
            const std::uint32_t mode = memory.load32(p2_mode_load, render_mode_global);
            if (frame.mode_outside_4_to_7(mode)) {
                frame.mark_p2_mode_out();
                frame.call_layer_mode_one(0x424e6u, 0x424ebu);
                memory.store8(p2_flag_set_hi, frame.active_flag_slot(), 1u);
            } else {
                frame.mark_p2_mode_in();
                frame.call_layer_mode_zero(0x424f4u, 0x424f9u);
                memory.store8(p2_flag_set_lo, frame.active_flag_slot(), 1u);
            }
        } else {
            frame.mark_p2_inactive();
            memory.store32(p2_type_clear, render_layer_type_global, 0u);
        }
        frame.call_layer_commit_ebx1(0x4250bu, 0x42510u);
        const std::uint32_t af = memory.load8(p2_flag_reload, frame.active_flag_slot());
        if (frame.reset_ebx_and_test_flag(af)) {
            frame.call_flush(0x4251au, 0x4251fu, 0x4251fu, 0x42524u);
        }
    }

    // Pass 3: bit 8 & [0x4c6842] -> layer 8
    {
        const std::uint32_t m = memory.load32(p3_mask_load, active_mask_global);
        const std::uint32_t bit = frame.extract_mask_bit(m, 8u);
        memory.store8(p3_flag_store, frame.active_flag_slot(), bit);
        bool ran = false;
        if (bit != 0u) {
            const std::uint32_t en = memory.load8(p3_enable_load, pass3_enable_global);
            const bool en_zero = frame.cmp_byte_zero(en);
            memory.store8(p3_enable_store, frame.active_flag_slot(), en);
            if (!en_zero) {
                ran = true;
                frame.mark_p3_active();
                const std::uint32_t def_t = memory.load32(p3_default_target, default_target_global);
                frame.push_zero(0x42546u);
                memory.store32(p3_target_store, active_target_global, def_t);
                frame.push_target_set_al1(0x4254cu, def_t);
                memory.store32(p3_type_store, render_layer_type_global, 8u);
                memory.store32(p3_param_store, render_layer_param_global, 0u);
                memory.store32(p3_ctx_store, render_layer_ctx_global, layer_context_addr);
                frame.call_layer_begin(0x42565u, 0x4256au);
                (void)memory.load32(p3_mode_load, render_mode_global);
                frame.call_layer_mode_zero(0x42571u, 0x42576u);
            } else {
                frame.mark_p3_gate_clear();
            }
        } else {
            frame.mark_p3_bit_clear();
        }
        if (!ran) {
            memory.store32(p3_type_clear, render_layer_type_global, 0u);
        }
        frame.call_layer_commit_ebx0(0x42580u, 0x42585u);
        const std::uint32_t af = memory.load8(p3_flag_reload, frame.active_flag_slot());
        if (!frame.cmp_byte_zero(af)) {
            frame.call_flush(0x4258bu, 0x42590u, 0x42590u, 0x42595u);
        }
    }

    // Pass 4: bit 7 -> layer 7
    {
        const std::uint32_t m = memory.load32(p4_mask_load, active_mask_global);
        const std::uint32_t bit = frame.extract_mask_bit(m, 7u);
        memory.store8(p4_flag_store, frame.active_flag_slot(), bit);
        if (bit != 0u) {
            frame.mark_p4_active();
            const std::uint32_t def_t = memory.load32(p4_default_target, default_target_global);
            frame.push_zero(0x425aau);
            memory.store32(p4_target_store, active_target_global, def_t);
            frame.push_target_set_al1(0x425b0u, def_t);
            memory.store32(p4_type_store, render_layer_type_global, 7u);
            memory.store32(p4_param_store, render_layer_param_global, 0u);
            memory.store32(p4_ctx_store, render_layer_ctx_global, layer_context_addr);
            frame.call_layer_begin(0x425c9u, 0x425ceu);
            (void)memory.load32(p4_mode_load, render_mode_global);
            frame.call_layer_mode_zero(0x425d5u, 0x425dau);
        } else {
            frame.mark_p4_inactive();
            memory.store32(p4_type_clear, render_layer_type_global, 0u);
        }
        frame.call_layer_commit_ebx0(0x425e4u, 0x425e9u);
        const std::uint32_t af = memory.load8(p4_flag_reload, frame.active_flag_slot());
        if (!frame.cmp_byte_zero(af)) {
            frame.call_flush(0x425efu, 0x425f4u, 0x425f4u, 0x425f9u);
        }
    }

    // Pass 5: bit 2 & [0x4c6843] -> layer 2
    {
        const std::uint32_t m = memory.load32(p5_mask_load, active_mask_global);
        const std::uint32_t bit = frame.extract_mask_bit(m, 2u);
        memory.store8(p5_flag_store, frame.active_flag_slot(), bit);
        bool ran = false;
        if (bit != 0u) {
            const std::uint32_t en = memory.load8(p5_enable_load, pass5_enable_global);
            const bool en_zero = frame.cmp_byte_zero(en);
            memory.store8(p5_enable_store, frame.active_flag_slot(), en);
            if (!en_zero) {
                ran = true;
                const std::uint32_t def_t = memory.load32(p5_default_target, default_target_global);
                frame.push_zero(0x4261bu);
                memory.store32(p5_target_store, active_target_global, def_t);
                frame.push_target_set_al1(0x42621u, def_t);
                memory.store32(p5_type_store, render_layer_type_global, 2u);
                memory.store32(p5_param_store, render_layer_param_global, 0u);
                memory.store32(p5_ctx_store, render_layer_ctx_global, layer_context_addr);
                frame.call_layer_begin(0x4263au, 0x4263fu);
                const std::uint32_t mode = memory.load32(p5_mode_load, render_mode_global);
                if (frame.mode_outside_4_to_7(mode)) {
                    frame.mark_p5_mode_out();
                    frame.call_layer_mode_one(0x42653u, 0x42658u);
                } else {
                    frame.mark_p5_mode_in();
                    frame.call_layer_mode_zero(0x4265cu, 0x42661u);
                }
            } else {
                frame.mark_p5_gate_clear();
            }
        } else {
            frame.mark_p5_bit_clear();
        }
        if (!ran) {
            memory.store32(p5_type_clear, render_layer_type_global, 0u);
        }
        frame.call_layer_commit_ebx0(0x4266bu, 0x42670u);
        const std::uint32_t af = memory.load8(p5_flag_reload, frame.active_flag_slot());
        if (!frame.cmp_byte_zero(af)) {
            frame.call_flush(0x42676u, 0x4267bu, 0x4267bu, 0x42680u);
        }
    }

    // Pass 6: byte [0x4ce272] bit 0 -> layer 0x10
    {
        const std::uint32_t b = memory.load8(p6_mask_load, active_mask_byte2_global);
        const std::uint32_t bit = frame.mask_low_bit(b);
        memory.store8(p6_flag_store, frame.active_flag_slot(), bit);
        if (bit != 0u) {
            frame.mark_p6_active();
            const std::uint32_t def_t = memory.load32(p6_default_target, default_target_global);
            frame.push_zero(0x42692u);
            memory.store32(p6_target_store, active_target_global, def_t);
            frame.push_target_set_al1(0x42698u, def_t);
            memory.store32(p6_type_store, render_layer_type_global, 0x10u);
            memory.store32(p6_param_store, render_layer_param_global, 0u);
            memory.store32(p6_ctx_store, render_layer_ctx_global, layer_context_addr);
            frame.call_layer_begin(0x426b1u, 0x426b6u);
            (void)memory.load32(p6_mode_load, render_mode_global);
            frame.call_layer_mode_zero(0x426bdu, 0x426c2u);
            memory.store8(p6_flag_set, frame.active_flag_slot(), 1u);
        } else {
            frame.mark_p6_inactive();
            memory.store32(p6_type_clear, render_layer_type_global, 0u);
        }
        frame.call_layer_commit_ebx0(0x426d1u, 0x426d6u);
        const std::uint32_t af = memory.load8(p6_flag_reload, frame.active_flag_slot());
        if (!frame.cmp_byte_zero(af)) {
            frame.call_flush(0x426dcu, 0x426e1u, 0x426e1u, 0x426e6u);
        }
    }

    // Pass 7: auxiliary 0x0f
    if (frame.call_aux_layer(aux_pass7_id, 0x426ebu, 0x426f0u)) {
        frame.mark_p7_active();
        frame.call_flush(0x426f4u, 0x426f9u, 0x426f9u, 0x426feu);
    } else {
        frame.mark_p7_inactive();
    }

    // Pass 8: auxiliary 0x15 + epilogue
    if (frame.call_aux_layer(aux_pass8_id, 0x42703u, 0x42708u)) {
        frame.mark_p8_active();
        frame.call_flush(0x4270cu, 0x42711u, 0x42711u, 0x42716u);
        const std::uint32_t restored = memory.load32(ep_act_saved_mask, saved_mask_global);
        frame.pop_edi_esi(0x4271cu, 0x4271du);
        memory.store32(ep_act_clear_state_a, saved_state_a_global, 0u);
        memory.store32(ep_act_restore_mask, active_mask_global, restored);
        frame.pop_ebx_ret(0x4272au, 0x4272bu);
    } else {
        frame.mark_p8_inactive();
        const std::uint32_t restored = memory.load32(ep_inact_saved_mask, saved_mask_global);
        frame.pop_edi_esi(0x42733u, 0x42734u);
        memory.store32(ep_inact_clear_state_a, saved_state_a_global, 0u);
        memory.store32(ep_inact_restore_mask, active_mask_global, restored);
        frame.pop_ebx_ret(0x42740u, 0x42741u);
    }
}
} // namespace transparent_group
} // namespace halo2::native_transparent_group
