#pragma once
// Native TU1.5 object function input evaluator (BEC50).
// Dispatches compiled object-function input symbols (health, shields, region
// count ratio, LCG random, velocity heading via FPATAN+C1F90, global animation
// timers, and helper queries BAC00..C3910, BE9A0, 15B2D0), clamps outputs to
// [0, 1], and writes the scalar value and active flag.
#include <cstdint>

namespace halo2::native_object_function_input_eval {

inline constexpr std::uint32_t objects_global = 0x4ecbd0u;
inline constexpr std::uint32_t tags_global = 0x4f0414u;
inline constexpr std::uint32_t world_state_global = 0x4ecc20u;
inline constexpr std::uint32_t game_engine_global = 0x4f3218u;
inline constexpr std::uint32_t global_timers_global = 0x4eabc4u;
inline constexpr std::uint32_t one_constant = 0x46a0d0u;
inline constexpr std::uint32_t half_constant = 0x46a0ccu;
inline constexpr std::uint32_t vel_eps_addr = 0x46a0f8u;
inline constexpr std::uint32_t inv_two_pi_addr = 0x46a614u;
inline constexpr std::uint32_t u32_fixup_addr = 0x46a0c8u;
inline constexpr std::uint32_t inv_65536_addr = 0x46a160u;
inline constexpr std::uint32_t handle_mask = 0xffffu;
inline constexpr std::uint32_t none = 0xffffffffu;

enum class Access {
    arg_obj_handle,
    objects_table,
    objects_data,
    obj_entry,
    arg_symbol_id,
    init_found_true,
    init_tmp_zero,
    obj_flag_10a,
    bac00_vel_z_x87,
    load_vel_eps_x87,
    bac00_vel_x_x87,
    world_state_ptr,
    bac00_vel_y_x87,
    world_state_1c,
    store_atan_val,
    reload_atan_val,
    load_inv_two_pi,
    load_half_heading,
    obj_tag_handle,
    tags_table,
    obj_tag_def,
    model_tag_handle,
    model_tag_def,
    model_region_total,
    obj_region_byte_b1,
    obj_field_ec,
    obj_field_f0_direct,
    store_lcg_int,
    load_lcg_x87,
    load_u32_fixup,
    load_inv_65536,
    store_lcg_float,
    reload_lcg_float,
    obj_field_f8,
    game_engine_ptr,
    game_engine_mode,
    obj_type_byte_aa,
    obj_field_13c,
    obj_field_f0_alive,
    load_one_direct,
    set_found_false,
    obj_field_f4,
    obj_field_f0_sub,
    load_one_sub,
    timers_ptr_74,
    timer_val_74,
    timers_ptr_70,
    timer_val_70,
    timers_ptr_78,
    timer_val_78,
    reload_be9a0_val,
    timers_ptr_7c,
    timer_val_7c,
    load_one_clamp,
    arg_out_val_ptr,
    store_out_val,
    arg_out_active_force,
    load_found_force,
    store_active_force,
    arg_out_active_pos,
    store_active_pos,
    load_found_pos,
    arg_out_active_zero,
    store_active_zero,
    load_found_zero,
    count,
};

struct Kept {
    std::uint32_t force_active_ebx{};
    std::uint32_t obj_ptr{};
};

template<class Memory, class Frame>
void eval_object_function_input(Memory &memory, Frame &frame) {
    using enum Access;
    frame.save_ecx();
    const auto obj_h = memory.load32(arg_obj_handle, frame.slot(0x08u));
    const auto objs = memory.load32(objects_table, objects_global);
    const auto obj_data = memory.load32(objects_data, objs + 0x44u);
    const auto obj_off = frame.prepare_obj_and_save_ebx_esi(obj_h);
    Kept kept{};
    kept.obj_ptr = memory.load32(obj_entry, obj_data + obj_off * 4u + 8u);
    const auto sym_id = memory.load32(arg_symbol_id, frame.slot(0x14u));
    frame.init_and_compare_root(sym_id);
    memory.store8(init_found_true, frame.slot(0x10u), 1u);
    memory.store32(init_tmp_zero, frame.slot(0x08u), frame.xmm_bits(0u));

    enum class Tail { clamp, zero, one, done };
    Tail tail = Tail::done;

    if (frame.root_greater()) {
        const auto r1 = frame.cmp_sym(0xbee84u, 0x1800055au);
        if (r1 > 0) {
            const auto r2 = frame.cmp_sym(0xbef75u, 0x1a00071cu);
            if (r2 > 0) {
                if (frame.cmp_sym(0xbefb9u, 0x1a00071du) == 0) {
                    const auto tp = memory.load32(timers_ptr_7c, global_timers_global);
                    frame.set_xmm0(memory.load32(timer_val_7c, tp + 0x7cu));
                    tail = Tail::clamp;
                } else if (frame.cmp_imm_le(0x1d0005fcu) || frame.cmp_sym(0xbefc7u, 0x1d0005feu) > 0) {
                    memory.store8(set_found_false, frame.slot(0x10u), 0u);
                    tail = Tail::done;
                } else {
                    frame.call_be9a0(kept);
                    frame.set_xmm0(memory.load32(reload_be9a0_val, frame.slot(0x08u)));
                    frame.set_force_from_al(kept);
                    tail = Tail::clamp;
                }
            } else if (r2 == 0) {
                const auto tp = memory.load32(timers_ptr_78, global_timers_global);
                frame.set_xmm0(memory.load32(timer_val_78, tp + 0x78u));
                tail = Tail::clamp;
            } else {
                const auto step = frame.high_sub_chain();
                if (step == 0) {
                    frame.call_be9a0(kept);
                    frame.set_xmm0(memory.load32(reload_be9a0_val, frame.slot(0x08u)));
                    frame.set_force_from_al(kept);
                    tail = Tail::clamp;
                } else if (step == 1) {
                    const auto tp = memory.load32(timers_ptr_70, global_timers_global);
                    frame.set_xmm0(memory.load32(timer_val_70, tp + 0x70u));
                    tail = Tail::clamp;
                } else if (step == 2) {
                    const auto tp = memory.load32(timers_ptr_74, global_timers_global);
                    frame.set_xmm0(memory.load32(timer_val_74, tp + 0x74u));
                    tail = Tail::clamp;
                } else {
                    memory.store8(set_found_false, frame.slot(0x10u), 0u);
                    tail = Tail::done;
                }
            }
        } else if (r1 == 0) {
            frame.set_xmm0(memory.load32(obj_field_f0_sub, kept.obj_ptr + 0xf0u));
            frame.sub_xmm0(memory.load32(load_one_sub, one_constant));
            tail = Tail::clamp;
        } else {
            const auto r2 = frame.cmp_sym(0xbee95u, 0x130006bbu);
            if (r2 > 0) {
                if (frame.cmp_sym(0xbef33u, 0x15000557u) == 0) {
                    frame.set_xmm0(memory.load32(obj_field_f4, kept.obj_ptr + 0xf4u));
                    tail = Tail::clamp;
                } else if (frame.cmp_imm_le(0x170005f9u)) {
                    memory.store8(set_found_false, frame.slot(0x10u), 0u);
                    tail = Tail::done;
                } else if (frame.cmp_sym(0xbef41u, 0x170005fbu) <= 0) {
                    frame.call_be9a0(kept);
                    frame.set_xmm0(memory.load32(reload_be9a0_val, frame.slot(0x08u)));
                    frame.set_force_from_al(kept);
                    tail = Tail::clamp;
                } else {
                    memory.store8(set_found_false, frame.slot(0x10u), 0u);
                    tail = Tail::done;
                }
            } else if (r2 == 0) {
                frame.call_zero_xmm2(0xbef26u, 0xc3910u, kept);
                tail = Tail::clamp;
            } else {
                if (frame.cmp_sym(0xbeea6u, 0xf0005acu) == 0) {
                    const auto gep = memory.load32(game_engine_ptr, game_engine_global);
                    const auto gmode = memory.load32(game_engine_mode, gep + 8u);
                    bool zero_out = false;
                    if (frame.game_mode_is_2(gmode)) {
                        const auto otype = memory.load8(obj_type_byte_aa, kept.obj_ptr + 0xaau);
                        if (frame.type_bit_in_01(otype)) {
                            const auto f13c = memory.load32(obj_field_13c, kept.obj_ptr + 0x13cu);
                            if (frame.field_13c_valid(f13c)) {
                                if (frame.call_15b2d0_nonpos(kept)) {
                                    zero_out = true;
                                }
                            }
                        }
                    }
                    if (zero_out) {
                        tail = Tail::zero;
                    } else {
                        const auto f0 = memory.load32(obj_field_f0_alive, kept.obj_ptr + 0xf0u);
                        tail = frame.alive_val_is_nonzero(f0) ? Tail::zero : Tail::one;
                    }
                } else if (frame.cmp_sym(0xbeeadu, 0x100006b4u) == 0) {
                    tail = Tail::one;
                } else if (frame.cmp_sym(0xbeeb4u, 0x13000556u) == 0) {
                    frame.set_xmm0(memory.load32(obj_field_f8, kept.obj_ptr + 0xf8u));
                    tail = Tail::clamp;
                } else {
                    memory.store8(set_found_false, frame.slot(0x10u), 0u);
                    tail = Tail::done;
                }
            }
        }
    } else if (frame.root_equal()) {
        const auto lcg = frame.compute_lcg_u16();
        memory.store32(store_lcg_int, frame.slot(0x14u), lcg);
        const auto lcg_r = memory.load32(load_lcg_x87, frame.slot(0x14u));
        if (frame.push_lcg_needs_fixup(lcg_r)) {
            frame.add_x87(memory.load32(load_u32_fixup, u32_fixup_addr));
        }
        frame.mul_x87(memory.load32(load_inv_65536, inv_65536_addr));
        memory.store32(store_lcg_float, frame.slot(0x08u), frame.spill_pop_x87());
        frame.set_xmm0(memory.load32(reload_lcg_float, frame.slot(0x08u)));
        tail = Tail::clamp;
    } else {
        const auto r1 = frame.cmp_sym(0xbec96u, 0xa0006b6u);
        if (r1 > 0) {
            const auto r2 = frame.cmp_sym(0xbede2u, 0xd000558u);
            if (r2 > 0) {
                if (frame.cmp_sym(0xbee2bu, 0xd0005ffu) == 0) {
                    frame.call_be9a0(kept);
                    frame.set_xmm0(memory.load32(reload_be9a0_val, frame.slot(0x08u)));
                    frame.set_force_from_al(kept);
                    tail = Tail::clamp;
                } else if (frame.cmp_sym(0xbee36u, 0xf000559u) == 0) {
                    frame.set_xmm0(memory.load32(obj_field_f0_direct, kept.obj_ptr + 0xf0u));
                    tail = Tail::clamp;
                } else {
                    memory.store8(set_found_false, frame.slot(0x10u), 0u);
                    tail = Tail::done;
                }
            } else if (r2 == 0) {
                frame.set_xmm0(memory.load32(obj_field_ec, kept.obj_ptr + 0xecu));
                tail = Tail::clamp;
            } else {
                const auto step = frame.mid_sub_chain();
                if (step == 0) {
                    tail = Tail::one;
                } else if (step == 1) {
                    frame.call_zero_xmm2(0xbee11u, 0xbeb40u, kept);
                    tail = Tail::clamp;
                } else if (step == 2) {
                    frame.call_zero_xmm2(0xbee04u, 0xbeb90u, kept);
                    tail = Tail::clamp;
                } else {
                    memory.store8(set_found_false, frame.slot(0x10u), 0u);
                    tail = Tail::done;
                }
            }
        } else if (r1 == 0) {
            frame.call_zero_xmm2(0xbedd5u, 0xbeb00u, kept);
            tail = Tail::clamp;
        } else {
            const auto r2 = frame.cmp_sym(0xbeca7u, 0x700055cu);
            if (r2 > 0) {
                if (frame.cmp_sym(0xbed42u, 0x700055du) == 0) {
                    const auto otag = memory.load32(obj_tag_handle, kept.obj_ptr);
                    const auto tags = memory.load32(tags_table, tags_global);
                    const auto ooff = frame.tag_off_ecx(otag);
                    const auto odef = memory.load32(obj_tag_def, ooff + tags + 8u);
                    const auto mtag = memory.load32(model_tag_handle, odef + 0x38u);
                    const auto moff = frame.tag_off_ecx(mtag);
                    const auto mdef = memory.load32(model_tag_def, moff + tags + 8u);
                    const auto total = memory.load32(model_region_total, mdef + 0x50u);
                    if (frame.region_total_positive(total)) {
                        const auto b1 = memory.load8(obj_region_byte_b1, kept.obj_ptr + 0xb1u);
                        frame.compute_region_ratio(b1, total);
                        tail = Tail::clamp;
                    } else {
                        tail = Tail::done;
                    }
                } else if (frame.cmp_sym(0xbed49u, 0x70006bau) == 0) {
                    frame.call_zero_xmm2(0xbed65u, 0xbebe0u, kept);
                    tail = Tail::clamp;
                } else if (frame.cmp_sym(0xbed50u, 0x90006b5u) == 0) {
                    frame.call_beaa0(kept);
                    tail = Tail::clamp;
                } else {
                    memory.store8(set_found_false, frame.slot(0x10u), 0u);
                    tail = Tail::done;
                }
            } else if (r2 == 0) {
                const auto vptr = frame.call_bac00(kept);
                frame.push_abs_x87(memory.load32(bac00_vel_z_x87, vptr + 0x0cu));
                const auto veps = memory.load32(load_vel_eps_x87, vel_eps_addr);
                if (frame.vel_within_eps(veps)) {
                    tail = Tail::one;
                } else {
                    frame.push_x87(memory.load32(bac00_vel_x_x87, vptr + 4u));
                    const auto wsp = memory.load32(world_state_ptr, world_state_global);
                    frame.push_x87(memory.load32(bac00_vel_y_x87, vptr + 8u));
                    const auto ws1c = memory.load32(world_state_1c, wsp + 0x1cu);
                    frame.fpatan_and_push_edx(ws1c);
                    memory.store32(store_atan_val, frame.slot(0x18u), frame.spill_pop_x87());
                    frame.set_xmm0(memory.load32(reload_atan_val, frame.slot(0x18u)));
                    frame.call_c1f90(kept);
                    frame.mul_xmm0(memory.load32(load_inv_two_pi, inv_two_pi_addr));
                    frame.add_xmm0_and_zero_xmm2(memory.load32(load_half_heading, half_constant));
                    tail = Tail::clamp;
                }
            } else {
                if (frame.cmp_sym(0xbecb4u, 0x30005a6u) == 0) {
                    tail = Tail::one;
                } else if (frame.cmp_sym(0xbecbfu, 0x40005a7u) == 0) {
                    tail = Tail::zero;
                } else if (frame.cmp_sym(0xbeccau, 0x500055bu) == 0) {
                    const auto fl = memory.load8(obj_flag_10a, kept.obj_ptr + 0x10au);
                    tail = frame.flag_10a_bit2_zero(fl) ? Tail::one : Tail::done;
                } else {
                    memory.store8(set_found_false, frame.slot(0x10u), 0u);
                    tail = Tail::done;
                }
            }
        }
    }

    if (tail == Tail::clamp) {
        if (frame.val_below_zero()) {
            frame.set_xmm0_from_xmm2();
        } else {
            const auto one = memory.load32(load_one_clamp, one_constant);
            frame.clamp_above_one(one);
        }
    } else if (tail == Tail::zero) {
        frame.set_xmm0_from_xmm2();
    } else if (tail == Tail::one) {
        frame.set_xmm0(memory.load32(load_one_direct, one_constant));
    }

    const auto out_val = memory.load32(arg_out_val_ptr, frame.slot(0x18u));
    frame.pop_esi_and_test_force(kept);
    memory.store32(store_out_val, out_val, frame.xmm_bits(0u));
    if (frame.pop_ebx_and_is_force()) {
        const auto out_act = memory.load32(arg_out_active_force, frame.slot(0x14u));
        (void)memory.load8(load_found_force, frame.slot(0x08u));
        memory.store8(store_active_force, out_act, 1u);
        frame.finish_force();
    } else if (frame.val_above_zero_exit()) {
        const auto out_act = memory.load32(arg_out_active_pos, frame.slot(0x14u));
        const auto one_b = frame.set_eax_1();
        memory.store8(store_active_pos, out_act, one_b);
        (void)memory.load8(load_found_pos, frame.slot(0x08u));
        frame.finish_pos();
    } else {
        const auto out_act = memory.load32(arg_out_active_zero, frame.slot(0x14u));
        const auto zero_b = frame.clear_eax();
        memory.store8(store_active_zero, out_act, zero_b);
        (void)memory.load8(load_found_zero, frame.slot(0x08u));
        frame.finish_zero();
    }
}

} // namespace halo2::native_object_function_input_eval
