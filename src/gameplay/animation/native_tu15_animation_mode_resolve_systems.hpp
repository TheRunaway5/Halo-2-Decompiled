#pragma once
// Native TU1.5 animation mode & inherited-graph overlay resolver (1D46A0).
// Resolves desired animation class/type/mode/action identifiers against a
// model animation graph (with fallback action 0x400000C and 5-step wildcard
// 0x30000D9 search), then runs the 5-combination (c,t,m .. ANY,ANY,ANY)
// overlay lookup on the primary graph and each inherited graph, invoking
// 126200 on flagged animation entries.
#include <cstdint>

namespace halo2::native_animation_mode_resolve {

inline constexpr std::uint32_t tags_global = 0x4f0414u;
inline constexpr std::uint32_t fallback_action_id = 0x400000cu;
inline constexpr std::uint32_t wildcard_id = 0x30000d9u;
inline constexpr std::uint32_t none = 0xffffffffu;
inline constexpr std::uint32_t none16 = 0xffffu;
inline constexpr std::uint32_t handle_mask = 0xffffu;
inline constexpr std::uint32_t inherit_stride = 0x20u;

enum class Access {
    mgr_graph_datum,
    tags_base_1,
    graph_def_ptr,
    arg3_param,
    arg2_param,
    save_graph_def,
    arg1_param,
    arg0_param,
    init_found_flag,
    copy_in_0,
    store_out_0,
    copy_in_1,
    store_out_1,
    copy_in_2,
    store_out_2,
    copy_in_3,
    store_out_3,
    exact_in_2,
    exact_in_1,
    exact_in_0,
    reload_graph_exact,
    exact_in_3,
    exact_res_word,
    arg5_out_id_1,
    store_out_id_1,
    check_out_id_1,
    set_found_1,
    arg4_flags_1,
    fb_in_2,
    fb_in_1,
    fb_in_0,
    reload_graph_fb,
    fb_res_word,
    arg5_out_id_2,
    store_out_id_2,
    check_out_id_2,
    store_fb_action,
    set_found_2,
    arg5_out_id_3,
    check_out_id_3,
    arg4_flags_2,
    wc_in_2,
    wc_in_1,
    wc_in_0,
    save_wc_mode,
    save_wc_type,
    reload_graph_wc1,
    set_found_wc1,
    load_wc_type_2,
    reload_graph_wc2,
    set_found_wc2,
    store_wc2_mode,
    load_wc_mode_3,
    reload_graph_wc3,
    set_found_wc3,
    store_wc3_type,
    reload_graph_wc4,
    set_found_wc4,
    store_wc4_type,
    store_wc4_mode,
    set_found_wc5,
    store_wc5_class,
    store_wc5_type,
    store_wc5_mode,
    load_found_check,
    p0_out_type,
    p0_out_class,
    p0_graph_def,
    p0_out_mode,
    p0_save_mode,
    p0_save_type,
    p0_save_class,
    pass_load_k0,
    pass_load_k1,
    pass_load_k2,
    pass_cnt_1,
    pass_reload_graph,
    pass_arr_ptr,
    pass_arr_elem,
    pass_graph_b0,
    pass_anim_flag,
    pass_cnt_2,
    pass_reload_graph_early,
    inh_count_init,
    init_inh_idx,
    init_inh_off,
    reload_graph_inh_loop,
    load_inh_idx_1,
    inh_data_ptr,
    load_inh_off_add,
    inh_tag_datum,
    tags_base_inh,
    inh_graph_ptr,
    load_inh_idx_step,
    load_inh_off_step,
    reload_graph_inh_step,
    inh_count_step,
    store_inh_idx_step,
    store_inh_off_step,
    load_found_ret,
    count,
};

struct Kept {
    std::uint32_t out_ids = 0;   // edi (phase 1), then loop idx
    std::uint32_t in_ids = 0;    // esi (phase 1)
    std::uint32_t out_type = 0;  // ebx = out_ids + 4 (phase 1), then modes/graph
    std::uint32_t out_mode = 0;  // ebp = out_ids + 8 (phase 1), then graph/modes
    std::uint32_t graph = 0;
    std::uint32_t modes = 0;
};

template<class Boundary>
void run_overlay_pass(Boundary &b, unsigned pass, std::uint32_t modes_ptr, std::uint32_t graph_ptr,
                      Kept &kept) {
    using enum Access;
    b.begin_pass(pass);
    const std::uint32_t lvl1 = b.call_pass_lvl1(pass, modes_ptr, kept);
    if (!b.test_dword_nz(lvl1)) {
        b.hit_overlay_lvl1_miss();
        if (pass == 1u) kept.graph = b.read4(pass_reload_graph_early, b.slot(0x14u));
        return;
    }
    const std::uint32_t lvl2 = b.call_pass_lvl2(pass, lvl1, kept);
    if (!b.test_dword_nz(lvl2)) {
        b.hit_overlay_lvl2_miss();
        if (pass == 1u) kept.graph = b.read4(pass_reload_graph_early, b.slot(0x14u));
        return;
    }
    const std::uint32_t entry = b.call_pass_lvl3(pass, lvl2, kept);
    if (!b.test_dword_nz(entry)) {
        b.hit_overlay_lvl3_miss();
        if (pass == 1u) kept.graph = b.read4(pass_reload_graph_early, b.slot(0x14u));
        return;
    }
    const std::uint32_t cnt = b.read4(pass_cnt_1, entry + 0x24u);
    if (!b.zero_edi_and_test_gt0(cnt)) {
        b.hit_overlay_empty();
        if (pass == 1u) kept.graph = b.read4(pass_reload_graph_early, b.slot(0x14u));
        return;
    }
    if (pass == 0u || pass == 1u) {
        graph_ptr = b.read4(pass_reload_graph, b.slot(0x14u));
        kept.graph = graph_ptr;
    }
    std::uint32_t idx = 0u;
    for (;;) {
        const std::uint32_t arr = b.read4(pass_arr_ptr, entry + 0x28u);
        const std::uint32_t anim_idx = b.read4(pass_arr_elem, arr + idx * 4u);
        const std::uint32_t b0_base = b.read4(pass_graph_b0, graph_ptr + 0xb0u);
        const std::uint32_t anim_ptr = b.compute_anim_entry(pass, b0_base, anim_idx);
        const std::uint32_t flg = b.read1(pass_anim_flag, anim_ptr + 0x10u);
        if (!b.test_byte_nz(flg)) {
            b.hit_overlay_entry_skip();
        } else {
            b.hit_overlay_entry_call();
            b.call_126200(pass, kept);
        }
        const std::uint32_t lim = b.read4(pass_cnt_2, entry + 0x24u);
        idx = b.inc_edi_cmp(idx, lim);
        if (!b.signed_lt_flag()) break;
    }
}

template<class Boundary>
void resolve_animation_mode(Boundary &b) {
    using enum Access;
    Kept kept{};
    std::uint32_t mgr = 0u;
    b.prologue(kept, mgr);

    const std::uint32_t g_datum = b.read4(mgr_graph_datum, mgr + 0x68u);
    const std::uint32_t g_mask = b.mask_ecx_and_save_esi(g_datum, kept);
    const std::uint32_t tbase = b.read4(tags_base_1, tags_global);
    const std::uint32_t g_off = b.shift_ecx_4(g_mask);
    const std::uint32_t graph_def = b.read4(graph_def_ptr, tbase + g_off + 8u);
    b.init_via_1d45a0(mgr, graph_def, kept);

    // Copy desired 4-word ID tuple into out_ids.
    b.prep_copy_ids(kept);
    const std::uint32_t d0 = b.read4(copy_in_0, kept.in_ids);
    b.write4(store_out_0, kept.out_ids, d0);
    const std::uint32_t d1 = b.read4(copy_in_1, kept.in_ids + 4u);
    b.write4(store_out_1, kept.out_ids + 4u, d1);
    const std::uint32_t d2 = b.read4(copy_in_2, kept.in_ids + 8u);
    b.write4(store_out_2, kept.out_ids + 8u, d2);
    const std::uint32_t d3 = b.read4(copy_in_3, kept.in_ids + 0xcu);
    b.write4(store_out_3, kept.out_ids + 0xcu, d3);

    // Attempt exact lookup via 1E3420.
    const std::uint32_t res1_ptr = b.call_1e3420_exact(kept);
    const std::uint32_t res1_word = b.read4(exact_res_word, res1_ptr);
    const std::uint32_t out_id1 = b.read4(arg5_out_id_1, b.slot(0x34u));
    b.write4(store_out_id_1, out_id1, res1_word);
    const std::uint32_t chk1 = b.read2(check_out_id_1, out_id1 + 2u);
    bool jump_to_overlays = false;
    if (!b.is_none16(chk1)) {
        b.hit_exact_hit();
        b.write1(set_found_1, b.slot(0x13u), 1u);
        jump_to_overlays = true;
    } else {
        const std::uint32_t fl1 = b.read1(arg4_flags_1, b.slot(0x30u));
        if (!b.test_bit1_byte(fl1)) {
            b.hit_exact_miss_no_bit1();
        } else {
            const std::uint32_t res2_ptr = b.call_1e3420_fallback(kept);
            const std::uint32_t res2_word = b.read4(fb_res_word, res2_ptr);
            const std::uint32_t out_id2 = b.read4(arg5_out_id_2, b.slot(0x34u));
            b.write4(store_out_id_2, out_id2, res2_word);
            const std::uint32_t chk2 = b.read2(check_out_id_2, out_id2 + 2u);
            if (!b.is_none16(chk2)) {
                b.hit_fallback_action_hit();
                b.write4(store_fb_action, kept.out_ids + 0xcu, fallback_action_id);
                b.write1(set_found_2, b.slot(0x13u), 1u);
            } else {
                b.hit_fallback_action_miss();
            }
        }
    }

    if (!jump_to_overlays) {
        const std::uint32_t out_id3 = b.read4(arg5_out_id_3, b.slot(0x34u));
        const std::uint32_t chk3 = b.read2(check_out_id_3, out_id3 + 2u);
        if (!b.is_none16(chk3)) {
            b.hit_post_action_already_found();
        } else {
            const std::uint32_t fl2 = b.read1(arg4_flags_2, b.slot(0x30u));
            if (!b.test_bit2_byte(fl2)) {
                b.hit_wildcard_no_bit2();
            } else {
                // 5-step wildcard search via 1E33D0.
                const std::uint32_t r1 = b.call_1e33d0_step1(kept);
                if (b.test_dword_nz(r1)) {
                    b.hit_wildcard_1_hit();
                    b.write1(set_found_wc1, b.slot(0x13u), 1u);
                    jump_to_overlays = true;
                } else {
                    const std::uint32_t r2 = b.call_1e33d0_step2(kept);
                    if (b.test_dword_nz(r2)) {
                        b.hit_wildcard_2_hit();
                        b.write1(set_found_wc2, b.slot(0x13u), 1u);
                        b.write4(store_wc2_mode, kept.out_mode, wildcard_id);
                        jump_to_overlays = true;
                    } else {
                        const std::uint32_t r3 = b.call_1e33d0_step3(kept);
                        if (b.test_dword_nz(r3)) {
                            b.hit_wildcard_3_hit();
                            b.write1(set_found_wc3, b.slot(0x13u), 1u);
                            b.write4(store_wc3_type, kept.out_type, wildcard_id);
                            jump_to_overlays = true;
                        } else {
                            const std::uint32_t r4 = b.call_1e33d0_step4(kept);
                            if (b.test_dword_nz(r4)) {
                                b.hit_wildcard_4_hit();
                                b.write1(set_found_wc4, b.slot(0x13u), 1u);
                                b.write4(store_wc4_type, kept.out_type, wildcard_id);
                                b.write4(store_wc4_mode, kept.out_mode, wildcard_id);
                                jump_to_overlays = true;
                            } else {
                                const std::uint32_t r5 = b.call_1e33d0_step5(kept);
                                if (b.test_dword_nz(r5)) {
                                    b.hit_wildcard_5_hit();
                                    b.write1(set_found_wc5, b.slot(0x13u), 1u);
                                    b.write4(store_wc5_class, kept.out_ids, wildcard_id);
                                    b.write4(store_wc5_type, kept.out_type, wildcard_id);
                                    b.write4(store_wc5_mode, kept.out_mode, wildcard_id);
                                    jump_to_overlays = true;
                                } else {
                                    b.hit_wildcard_5_miss();
                                }
                            }
                        }
                    }
                }
            }
        }
        if (!jump_to_overlays) {
            const std::uint32_t found_b = b.read1(load_found_check, b.slot(0x13u));
            if (!b.test_byte_nz(found_b)) {
                b.hit_return_not_found();
                const std::uint32_t ret_b = b.read1(load_found_ret, b.slot(0x13u));
                b.epilogue(ret_b);
                return;
            }
        }
    }

    // Primary graph 5-pass overlay resolution.
    kept.graph = graph_def;
    for (unsigned pass = 0u; pass < 5u; ++pass) {
        run_overlay_pass(b, pass, kept.modes, kept.graph, kept);
    }

    // Inherited graphs 5-pass overlay resolution.
    const std::uint32_t inh_cnt = b.read4(inh_count_init, kept.graph + 0x4cu);
    const bool has_inh = b.zero_ecx_and_test_gt0(inh_cnt);
    b.write4(init_inh_idx, b.slot(0x28u), 0u);
    if (!has_inh) {
        b.hit_no_inherited_graphs();
    } else {
        b.write4(init_inh_off, b.slot(0x24u), 0u);
        bool first_inh = true;
        std::uint32_t cur_cnt = inh_cnt;
        for (;;) {
            if (!first_inh) kept.graph = b.read4(reload_graph_inh_loop, b.slot(0x14u));
            first_inh = false;
            const std::uint32_t inh_idx = b.read4(load_inh_idx_1, b.slot(0x28u));
            std::uint32_t inh_graph = 0u;
            if (b.zero_ebx_and_cmp_lt(inh_idx, cur_cnt)) {
                const std::uint32_t idata = b.read4(inh_data_ptr, kept.graph + 0x50u);
                const std::uint32_t ioff = b.read4(load_inh_off_add, b.slot(0x24u));
                const std::uint32_t entry_ptr = b.add_eax(idata, ioff);
                const std::uint32_t itag = b.read4(inh_tag_datum, entry_ptr + 4u);
                if (b.is_none(itag)) {
                    b.hit_inherited_tag_none();
                } else {
                    b.hit_inherited_tag_valid();
                    const std::uint32_t tb2 = b.read4(tags_base_inh, tags_global);
                    const std::uint32_t toff2 = b.mask_and_shift_eax_4(itag);
                    inh_graph = b.read4(inh_graph_ptr, tb2 + toff2 + 8u);
                }
            }
            for (unsigned pass = 5u; pass < 10u; ++pass) {
                run_overlay_pass(b, pass, kept.modes, inh_graph, kept);
            }
            const std::uint32_t idx_s = b.read4(load_inh_idx_step, b.slot(0x28u));
            const std::uint32_t off_s = b.read4(load_inh_off_step, b.slot(0x24u));
            const std::uint32_t g_s = b.read4(reload_graph_inh_step, b.slot(0x14u));
            cur_cnt = b.read4(inh_count_step, g_s + 0x4cu);
            const std::uint32_t next_idx = b.step_inh_loop(idx_s, off_s, cur_cnt);
            b.write4(store_inh_idx_step, b.slot(0x28u), next_idx);
            b.write4(store_inh_off_step, b.slot(0x24u), b.gp_esi());
            if (!b.signed_lt_flag()) {
                b.hit_inherited_done();
                break;
            }
            b.hit_inherited_more();
        }
    }

    const std::uint32_t ret_b = b.read1(load_found_ret, b.slot(0x13u));
    b.epilogue(ret_b);
}

} // namespace halo2::native_animation_mode_resolve
