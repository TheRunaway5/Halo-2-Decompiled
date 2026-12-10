#pragma once
// Native game logic for TU1.5 player spawn and control update (14FEC0).
// Four-phase per-tick player orchestration:
//   1. Scan active players lacking a live unit: enqueue multiplayer spawns or
//      execute single-player spawn routines (160780 / 151BF0 / 151DA0 / 13B300 /
//      13B380 / 14F8A0).
//   2. Randomly shuffle-spawn queued multiplayer players (Fisher-Yates via
//      global LCG 4F3CD8), calling 151DA0 + 1617A0 or updating respawn timers.
//   3. Run 14F8F0, then walk each player's unit/dead-unit ancestry chain to
//      sync the root object's location marker word (+0x2C -> player+0x2A).
//   4. Iterate active players with control inputs (arg0), applying living-unit
//      controls (14FBC0 / 166A40 / 14FB60 / 1521B0 / 1EEDB0 / 1522E0 / 153070 /
//      153210) or dead/spectator respawn inputs (1656D0 / 22C3F0 / 22C3A0 /
//      B3630 / 165780).
#include <cstdint>

namespace halo2::native_player_spawn_and_control_update {

namespace globals {
inline constexpr std::uint32_t object_headers = 0x4ecbd0u;
inline constexpr std::uint32_t game_options = 0x4f3218u;
inline constexpr std::uint32_t rng_seed_ptr = 0x4f3cd8u;
inline constexpr std::uint32_t player_control_globals = 0x4f54f0u;
inline constexpr std::uint32_t players_array = 0x4f54f4u;
inline constexpr std::uint32_t game_state = 0x51df50u;
inline constexpr std::uint32_t game_time = 0x51df54u;
inline constexpr std::uint32_t ui_flag_0 = 0x556e00u;
inline constexpr std::uint32_t ui_flag_2 = 0x556e02u;
inline constexpr std::uint32_t ui_flag_3 = 0x556e03u;
} // namespace globals

inline constexpr std::uint32_t frame_size = 0x7cu;
inline constexpr std::uint32_t player_stride = 0x21cu;
inline constexpr std::uint32_t input_stride = 0x5cu;
inline constexpr std::uint32_t input_dwords = 0x17u;
inline constexpr std::uint32_t lcg_multiplier = 0x19660du;
inline constexpr std::uint32_t lcg_increment = 0x3c6ef35fu;
inline constexpr std::uint32_t none_handle = 0xffffffffu;

enum class Access : unsigned {
    // Phase 1
    p1_players_ptr,
    p1_limit,
    p1_bits_ptr,
    p1_bit_word,
    p1_datum_size,
    p1_data_ptr,
    p1_salt,
    p1_flags,
    p1_unit_handle,
    p1_game_options_mp,
    p1_game_mode,
    p1_mp_submode,
    p1_queue_store,
    p1_game_options_sp,
    p1_sp_submode,
    // Phase 2
    p2_last_idx_init,
    p2_last_ptr_init,
    p2_rng_ptr,
    p2_rng_load,
    p2_rng_store,
    p2_pick_handle,
    p2_players_ptr_timer,
    p2_players_data_timer,
    p2_player_flags_timer,
    p2_game_time_ptr,
    p2_ticks_per_sec,
    p2_game_options_timer,
    p2_respawn_seconds,
    p2_float_spill_store,
    p2_float_push_load,
    p2_int_spill_store,
    p2_int_reload,
    p2_respawn_ticks_store,
    p2_last_idx_cmp,
    p2_last_ptr_swap_load,
    p2_last_handle_load,
    p2_swap_store,
    p2_last_idx_dec_load,
    p2_last_ptr_dec_load,
    p2_last_idx_dec_store,
    p2_last_ptr_dec_store,
    // Phase 3
    p3_players_ptr,
    p3_object_headers_ptr,
    p3_limit,
    p3_bits_ptr,
    p3_bit_word,
    p3_datum_size,
    p3_data_ptr,
    p3_unit_handle,
    p3_dead_unit_handle,
    p3_object_data_walk,
    p3_parent_obj_ptr,
    p3_parent_handle,
    p3_object_data_root,
    p3_root_obj_ptr,
    p3_root_marker_word,
    p3_player_marker_store,
    // Phase 4
    p4_save_players_ptr,
    p4_init_iter_index,
    p4_iter_index_load,
    p4_players_reload,
    p4_limit,
    p4_bits_ptr,
    p4_bit_word,
    p4_datum_size,
    p4_data_ptr,
    p4_salt,
    p4_iter_index_save,
    p4_inputs_arg,
    p4_active_mask,
    p4_slot_save,
    p4_unit_handle_check,
    p4_object_headers_live,
    p4_object_data_live,
    p4_unit_obj_ptr,
    p4_unit_flag_134,
    p4_input_flag_1d,
    p4_game_state_ptr,
    p4_game_state_6,
    p4_game_state_22,
    p4_ui_flag_3_store,
    p4_ui_flag_0_store,
    p4_ui_flag_2_store,
    p4_ctrl_globals_ptr,
    p4_ctrl_globals_6,
    p4_ctrl_globals_7,
    p4_slot_reload,
    p4_players_ptr_ctrl,
    p4_players_data_ctrl,
    p4_player_28_ctrl,
    p4_saved_local_34_load,
    p4_saved_local_38_load,
    p4_saved_local_34_store,
    p4_saved_local_38_store,
    p4_unit_handle_1522e0,
    p4_unit_handle_153070,
    p4_unit_12c_check,
    p4_unit_handle_153210,
    p4_player_28_spect,
    p4_input_flag_1c,
    p4_player_flags_btn,
    p4_player_flags_btn_store,
    p4_game_options_spect,
    p4_spect_submode,
    p4_local_14_b3630,
    p4_player_flag3_b3630_read,
    p4_player_flag3_b3630_write,
    p4_local_14_165780,
    p4_player_flag3_read,
    p4_player_flag3_write,
    p4_player_flags_nobtn,
    p4_player_flags_nobtn_store,
    count,
};

template<class Memory, class Frame>
void run(Memory &memory, Frame &frame) {
    using enum Access;

    frame.open_frame_and_call_14fdc0();

    // --- Phase 1: Scan active players needing spawn ---
    const std::uint32_t players = memory.load32(p1_players_ptr, globals::players_array);
    std::uint32_t queue_count = 0u;
    std::uint32_t iter_idx = frame.p1_init_loop();

    for (;;) {
        std::uint32_t idx = frame.p1_next_candidate(iter_idx);
        if (static_cast<std::int32_t>(idx) < 0) break;
        const std::uint32_t limit = memory.load32(p1_limit, players + 0x38u);
        if (!frame.p1_within_limit(idx, limit)) break;

        const std::uint32_t bits = memory.load32(p1_bits_ptr, players + 0x48u);
        bool found = false;
        for (;;) {
            const std::uint32_t word_idx = frame.p1_prepare_bit_mask(idx);
            const std::uint32_t word = memory.load32(p1_bit_word, bits + word_idx * 4u);
            if (frame.p1_bit_is_set(word)) {
                found = true;
                break;
            }
            idx = frame.p1_advance_scan(idx, limit);
            if (!frame.p1_scan_more()) break;
        }
        if (!found) break;
        if (frame.p1_idx_is_none(idx)) break;

        const std::uint32_t dsize = memory.load32(p1_datum_size, players + 0x24u);
        const std::uint32_t dptr = memory.load32(p1_data_ptr, players + 0x44u);
        const std::uint32_t player = frame.p1_compute_player_ptr(dsize, idx, dptr);
        const std::uint32_t salt = memory.load16(p1_salt, player + 0x00u);
        const std::uint32_t phandle = frame.p1_make_handle_and_save_iter(salt, idx);
        iter_idx = idx;

        const std::uint32_t pflags = memory.load16(p1_flags, player + 0x02u);
        if (!frame.p1_eligible_flags(pflags)) continue;
        const std::uint32_t uhandle = memory.load32(p1_unit_handle, player + 0x2cu);
        if (!frame.p1_lacks_unit(uhandle)) continue;

        const std::uint32_t opts = memory.load32(p1_game_options_mp, globals::game_options);
        const std::uint32_t mode = memory.load32(p1_game_mode, opts + 0x08u);
        if (frame.p1_is_multiplayer(mode)) {
            const std::uint32_t sub = memory.load8(p1_mp_submode, opts + 0x0cu);
            if (frame.p1_mp_not_submode4(sub) && frame.p1_mp_ready_for_spawn()) {
                memory.store32(p1_queue_store, frame.local(0x30u + queue_count * 4u), phandle);
                queue_count = frame.p1_increment_queue();
            } else {
                frame.p1_call_151bf0();
            }
        } else if (frame.p1_is_campaign(mode)) {
            const std::uint32_t opts_sp = memory.load32(p1_game_options_sp, globals::game_options);
            const std::uint32_t sub = memory.load8(p1_sp_submode, opts_sp + 0x0cu);
            if (frame.p1_sp_not_submode4(sub)) {
                if (frame.p1_sp_has_bit3(pflags)) {
                    frame.p1_sp_call_151da0();
                } else {
                    if (frame.p1_sp_call_13b300() && frame.p1_sp_call_13b380())
                        frame.p1_sp_call_14f8a0();
                }
            }
        }
    }

    // --- Phase 2: Shuffle-spawn queued multiplayer players ---
    if (frame.p2_has_queued(queue_count)) {
        const auto [last_idx0, last_ptr0] = frame.p2_init_tail(queue_count);
        memory.store32(p2_last_idx_init, frame.local(0x10u), last_idx0);
        memory.store32(p2_last_ptr_init, frame.local(0x14u), last_ptr0);

        for (;;) {
            std::uint32_t pick = frame.p2_zero_pick();
            if (frame.p2_multiple_remaining()) {
                const std::uint32_t rng_ptr = memory.load32(p2_rng_ptr, globals::rng_seed_ptr);
                const std::uint32_t seed = memory.load32(p2_rng_load, rng_ptr);
                const std::uint32_t next_seed = frame.p2_advance_lcg(seed);
                memory.store32(p2_rng_store, rng_ptr, next_seed);
                pick = frame.p2_random_index(next_seed);
            }

            const std::uint32_t phandle = memory.load32(p2_pick_handle, frame.local(0x30u + pick * 4u));
            const std::uint32_t slot_addr = frame.p2_pick_slot_addr(pick);
            if (frame.p2_ready_to_spawn()) {
                frame.p2_spawn_player();
            } else {
                const std::uint32_t parr = memory.load32(p2_players_ptr_timer, globals::players_array);
                const std::uint32_t pdata = memory.load32(p2_players_data_timer, parr + 0x44u);
                const std::uint32_t poff = frame.p2_player_offset(phandle);
                const std::uint32_t pflag = memory.load8(p2_player_flags_timer, poff + pdata + 0x02u);
                const std::uint32_t player = frame.p2_player_ptr(poff, pdata);
                if (frame.p2_wants_respawn_timer(pflag)) {
                    const std::uint32_t gt = memory.load32(p2_game_time_ptr, globals::game_time);
                    const std::uint32_t tps = memory.load16(p2_ticks_per_sec, gt + 0x02u);
                    const std::uint32_t opts = memory.load32(p2_game_options_timer, globals::game_options);
                    const std::uint32_t sec = memory.load32(p2_respawn_seconds, opts + 0x1bcu);
                    const std::uint32_t prod_bits = frame.p2_compute_respawn_float(sec, tps);
                    memory.store32(p2_float_spill_store, frame.local(0x18u), prod_bits);
                    const std::uint32_t spilled_f = memory.load32(p2_float_push_load, frame.local(0x18u));
                    frame.p2_x87_push_and_int_spill(spilled_f, p2_int_spill_store, frame.local(0x1cu));
                    const std::uint32_t ticks = memory.load32(p2_int_reload, frame.local(0x1cu));
                    memory.store32(p2_respawn_ticks_store, player + 0x164u, ticks);
                }
            }

            const std::uint32_t cur_last_idx = memory.load32(p2_last_idx_cmp, frame.local(0x10u));
            if (frame.p2_need_swap_with_last(pick, cur_last_idx)) {
                const std::uint32_t cur_last_ptr = memory.load32(p2_last_ptr_swap_load, frame.local(0x14u));
                const std::uint32_t last_val = memory.load32(p2_last_handle_load, cur_last_ptr);
                memory.store32(p2_swap_store, slot_addr, last_val);
            }

            const std::uint32_t dec_idx_in = memory.load32(p2_last_idx_dec_load, frame.local(0x10u));
            const std::uint32_t dec_ptr_in = memory.load32(p2_last_ptr_dec_load, frame.local(0x14u));
            const auto [next_idx, next_ptr, cont] = frame.p2_step_tail(dec_idx_in, dec_ptr_in);
            memory.store32(p2_last_idx_dec_store, frame.local(0x10u), next_idx);
            memory.store32(p2_last_ptr_dec_store, frame.local(0x14u), next_ptr);
            if (!cont) break;
        }
    }

    // --- Phase 3: Sync player root-object location marker ---
    frame.p3_call_14f8f0();
    const std::uint32_t p3_players = memory.load32(p3_players_ptr, globals::players_array);
    const std::uint32_t obj_headers = memory.load32(p3_object_headers_ptr, globals::object_headers);
    std::uint32_t p3_iter = frame.p3_init_loop();

    for (;;) {
        std::uint32_t idx = frame.p3_next_candidate(p3_iter);
        if (static_cast<std::int32_t>(idx) < 0) break;
        const std::uint32_t limit = memory.load32(p3_limit, p3_players + 0x38u);
        if (!frame.p3_within_limit(idx, limit)) break;

        const std::uint32_t bits = memory.load32(p3_bits_ptr, p3_players + 0x48u);
        bool found = false;
        for (;;) {
            const std::uint32_t word_idx = frame.p3_prepare_bit_mask(idx);
            const std::uint32_t word = memory.load32(p3_bit_word, bits + word_idx * 4u);
            if (frame.p3_bit_is_set(word)) {
                found = true;
                break;
            }
            idx = frame.p3_advance_scan(idx, limit);
            if (!frame.p3_scan_more()) break;
        }
        if (!found) break;
        if (frame.p3_idx_is_none(idx)) break;

        const std::uint32_t dsize = memory.load32(p3_datum_size, p3_players + 0x24u);
        const std::uint32_t dptr = memory.load32(p3_data_ptr, p3_players + 0x44u);
        const std::uint32_t player = frame.p3_compute_player_ptr(dsize, idx, dptr);
        p3_iter = idx;
        if (frame.p3_is_null_datum(player)) break;

        std::uint32_t obj_h = memory.load32(p3_unit_handle, player + 0x2cu);
        if (frame.p3_unit_is_none(obj_h)) {
            obj_h = memory.load32(p3_dead_unit_handle, player + 0x30u);
            if (frame.p3_dead_unit_is_none(obj_h)) continue;
        }

        std::uint32_t root_h = frame.p3_init_root_sentinel();
        if (frame.p3_walk_needed(obj_h)) {
            const std::uint32_t odata = memory.load32(p3_object_data_walk, obj_headers + 0x44u);
            do {
                root_h = obj_h;
                const std::uint32_t oslot = frame.p3_walk_slot(obj_h);
                const std::uint32_t obj = memory.load32(p3_parent_obj_ptr, odata + oslot * 4u + 0x08u);
                obj_h = memory.load32(p3_parent_handle, obj + 0x14u);
            } while (frame.p3_has_parent(obj_h));
        }

        const std::uint32_t odata_root = memory.load32(p3_object_data_root, obj_headers + 0x44u);
        const std::uint32_t rslot = frame.p3_root_slot(root_h);
        const std::uint32_t robj = memory.load32(p3_root_obj_ptr, odata_root + rslot * 4u + 0x08u);
        const std::uint32_t marker = memory.load16(p3_root_marker_word, robj + 0x2cu);
        if (frame.p3_marker_valid(marker))
            memory.store16(p3_player_marker_store, player + 0x2au, marker);
    }

    // --- Phase 4: Apply player control inputs ---
    memory.store32(p4_save_players_ptr, frame.local(0x24u), p3_players);
    memory.store32(p4_init_iter_index, frame.local(0x2cu), none_handle);

    for (;;) {
        const std::uint32_t prev = memory.load32(p4_iter_index_load, frame.local(0x2cu));
        std::uint32_t idx = frame.p4_inc_index(prev);
        if (static_cast<std::int32_t>(idx) < 0) break;

        const std::uint32_t parr = memory.load32(p4_players_reload, frame.local(0x24u));
        const std::uint32_t limit = memory.load32(p4_limit, parr + 0x38u);
        if (!frame.p4_within_limit(idx, limit)) break;

        const std::uint32_t bits = memory.load32(p4_bits_ptr, parr + 0x48u);
        bool found = false;
        for (;;) {
            const std::uint32_t word_idx = frame.p4_prepare_bit_mask(idx);
            const std::uint32_t word = memory.load32(p4_bit_word, bits + word_idx * 4u);
            if (frame.p4_bit_is_set(word)) {
                found = true;
                break;
            }
            idx = frame.p4_advance_scan(idx, limit);
            if (!frame.p4_scan_more()) break;
        }
        if (!found) break;
        if (frame.p4_idx_is_none(idx)) break;

        const std::uint32_t dsize = memory.load32(p4_datum_size, parr + 0x24u);
        const std::uint32_t dptr = memory.load32(p4_data_ptr, parr + 0x44u);
        const std::uint32_t d_off = frame.p4_datum_offset(dsize, idx);
        const std::uint32_t salt = memory.load16(p4_salt, d_off + dptr);
        const std::uint32_t player = frame.p4_finish_player_ptr(d_off, dptr);
        const std::uint32_t slot = frame.p4_make_handle_and_slot(salt, idx);
        memory.store32(p4_iter_index_save, frame.local(0x2cu), idx);

        const std::uint32_t inputs_base = memory.load32(p4_inputs_arg, frame.local(0x90u));
        const std::uint32_t active_mask = memory.load32(p4_active_mask, inputs_base + 0x08u);
        const std::uint32_t bit = frame.p4_shift_slot_bit(slot);
        memory.store32(p4_slot_save, frame.local(0x1cu), slot);
        if (!frame.p4_slot_is_active(active_mask, bit)) continue;

        const std::uint32_t input = frame.p4_compute_input_ptr(inputs_base, slot);
        if (!frame.p4_call_14fbc0()) continue;
        if (!frame.p4_input_nonnull(input)) continue;

        const std::uint32_t uhandle = memory.load32(p4_unit_handle_check, player + 0x2cu);
        bool live_unit = false;
        std::uint32_t unit_obj = 0u;
        if (frame.p4_has_unit_handle(uhandle)) {
            const std::uint32_t oh = memory.load32(p4_object_headers_live, globals::object_headers);
            const std::uint32_t od = memory.load32(p4_object_data_live, oh + 0x44u);
            const std::uint32_t uslot = frame.p4_unit_slot(uhandle);
            unit_obj = memory.load32(p4_unit_obj_ptr, od + uslot * 4u + 0x08u);
            const std::uint32_t f134 = memory.load8(p4_unit_flag_134, unit_obj + 0x134u);
            live_unit = frame.p4_unit_is_controllable(f134);
        }

        if (live_unit) {
            const std::uint32_t f1d = memory.load8(p4_input_flag_1d, input + 0x1du);
            if (frame.p4_input_has_1d(f1d)) {
                const std::uint32_t gs = memory.load32(p4_game_state_ptr, globals::game_state);
                const std::uint32_t b6 = memory.load8(p4_game_state_6, gs + 0x06u);
                if (frame.p4_gs6_nonzero(b6)) {
                    const std::uint32_t b22 = memory.load8(p4_game_state_22, gs + 0x22u);
                    if (frame.p4_gs22_nonzero(b22))
                        frame.p4_call_166a40_and_invert();
                    if (frame.p4_should_write_ui_flags()) {
                        memory.store8(p4_ui_flag_3_store, globals::ui_flag_3, 0u);
                        memory.store8(p4_ui_flag_0_store, globals::ui_flag_0, 0u);
                        memory.store8(p4_ui_flag_2_store, globals::ui_flag_2, 1u);
                    }
                }
            }

            const std::uint32_t pcg = memory.load32(p4_ctrl_globals_ptr, globals::player_control_globals);
            const std::uint32_t pcg6 = memory.load8(p4_ctrl_globals_6, pcg + 0x06u);
            if (frame.p4_ctrl6_is_zero(pcg6)) {
                frame.p4_copy_input_block();
                const std::uint32_t pcg7 = memory.load8(p4_ctrl_globals_7, pcg + 0x07u);
                if (frame.p4_ctrl7_nonzero(pcg7)) {
                    const std::uint32_t pslot = memory.load32(p4_slot_reload, frame.local(0x1cu));
                    const std::uint32_t pa = memory.load32(p4_players_ptr_ctrl, globals::players_array);
                    const std::uint32_t poff = frame.p4_mul_player_stride(pslot);
                    const std::uint32_t pd = memory.load32(p4_players_data_ctrl, pa + 0x44u);
                    const std::uint32_t f28 = memory.load16(p4_player_28_ctrl, poff + pd + 0x28u);
                    if (frame.p4_player_28_ctrl_valid(f28)) {
                        const std::uint32_t s34 = memory.load32(p4_saved_local_34_load, frame.local(0x34u));
                        const std::uint32_t s38 = memory.load32(p4_saved_local_38_load, frame.local(0x38u));
                        frame.p4_call_14fb60();
                        memory.store32(p4_saved_local_34_store, frame.local(0x34u), s34);
                        memory.store32(p4_saved_local_38_store, frame.local(0x38u), s38);
                    }
                }
                frame.p4_call_1521b0_and_1eedb0();
                const std::uint32_t uh1 = memory.load32(p4_unit_handle_1522e0, player + 0x2cu);
                frame.p4_call_1522e0(uh1);
                const std::uint32_t uh2 = memory.load32(p4_unit_handle_153070, player + 0x2cu);
                frame.p4_call_153070(uh2);
            } else {
                const std::uint32_t f12c = memory.load32(p4_unit_12c_check, unit_obj + 0x12cu);
                if (frame.p4_unit_12c_is_none(f12c)) {
                    (void)memory.load32(p4_unit_handle_153210, player + 0x2cu);
                    frame.p4_call_153210();
                }
            }
        } else {
            const std::uint32_t f28 = memory.load16(p4_player_28_spect, player + 0x28u);
            if (!frame.p4_spect_28_valid(f28)) continue;
            if (!frame.p4_call_1656d0()) continue;
            if (!frame.p4_call_22c3f0()) continue;

            const std::uint32_t f1c = memory.load8(p4_input_flag_1c, input + 0x1cu);
            if (frame.p4_spect_btn_pressed(f1c)) {
                frame.p4_clear_eax();
                const std::uint32_t pf = memory.load16(p4_player_flags_btn, player + 0x02u);
                if (frame.p4_spect_can_trigger(pf)) {
                    const std::uint32_t updated = frame.p4_set_player_bit9(pf);
                    memory.store16(p4_player_flags_btn_store, player + 0x02u, updated);
                    frame.p4_call_22c3a0();
                    const std::uint32_t opts = memory.load32(p4_game_options_spect, globals::game_options);
                    const std::uint32_t sub = memory.load8(p4_spect_submode, opts + 0x0cu);
                    if (frame.p4_spect_is_submode4(sub)) {
                        (void)memory.load32(p4_local_14_b3630, frame.local(0x14u));
                        frame.p4_call_b3630();
                        const std::uint32_t b3 = memory.load8(p4_player_flag3_b3630_read, player + 0x03u);
                        memory.store8(p4_player_flag3_b3630_write, player + 0x03u, frame.p4_clear_flag3_bit2(b3));
                        continue;
                    }
                    (void)memory.load32(p4_local_14_165780, frame.local(0x14u));
                    frame.p4_call_165780();
                }
                const std::uint32_t b3 = memory.load8(p4_player_flag3_read, player + 0x03u);
                memory.store8(p4_player_flag3_write, player + 0x03u, frame.p4_clear_flag3_bit2(b3));
            } else {
                frame.p4_clear_eax();
                const std::uint32_t pf = memory.load16(p4_player_flags_nobtn, player + 0x02u);
                const std::uint32_t updated = frame.p4_update_player_nobtn_flags(pf);
                memory.store16(p4_player_flags_nobtn_store, player + 0x02u, updated);
            }
        }
    }

    frame.finish();
}

} // namespace halo2::native_player_spawn_and_control_update
