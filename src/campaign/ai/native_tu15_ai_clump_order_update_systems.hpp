#pragma once
// Native TU1.5 AI clump order propagation and transition update (20ACC0).
// Pure systems logic: iterates over a sibling chain of AI clumps, applies a
// forced parent order or evaluates pending/timed order transitions via 29A9E0,
// 20B0F0, 211690, and 213D30, recurses into child clumps (20ACC0), and
// propagates the resulting order to each clump's linked props (20AEA0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_clump_order_update {

inline constexpr std::uint32_t ai_clumps_array_ptr = 0x52be80u;
inline constexpr std::uint32_t ai_props_array_ptr = 0x52be7cu;
inline constexpr std::uint32_t scenario_ptr = 0x4ecc20u;
inline constexpr std::uint32_t game_time_globals_ptr = 0x51df54u;
inline constexpr std::uint32_t active_clump_tag_global = 0x50ef04u;

inline constexpr std::uint32_t frame_size = 0x08u;
inline constexpr std::uint32_t clump_stride = 0x38u;
inline constexpr std::uint32_t prop_stride = 0x98u;
inline constexpr std::uint32_t squad_stride = 0x7cu;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t invalid_index16 = 0xffffu;
inline constexpr std::uint32_t clump_tag_bit = 0x40000000u;
inline constexpr std::uint8_t squad_keep_order_bit = 0x01u;

struct DataArray {
    std::byte pad0[0x44];
    std::uint32_t data;
};
static_assert(offsetof(DataArray, data) == 0x44u);

struct ClumpRecord {
    std::byte pad0[0x04];
    std::uint32_t first_child_clump;
    std::uint32_t first_prop;
    std::uint32_t next_sibling_clump;
    std::byte pad10[0x04];
    std::int16_t order_index;
    std::uint8_t order_active;
    std::byte pad17[0x01];
    std::uint32_t order_time;
    std::int16_t pending_order;
    std::int16_t timer;
    std::int16_t pending_zone;
    std::byte pad22[0x16];
};
static_assert(offsetof(ClumpRecord, first_child_clump) == 0x04u);
static_assert(offsetof(ClumpRecord, first_prop) == 0x08u);
static_assert(offsetof(ClumpRecord, next_sibling_clump) == 0x0cu);
static_assert(offsetof(ClumpRecord, order_index) == 0x14u);
static_assert(offsetof(ClumpRecord, order_active) == 0x16u);
static_assert(offsetof(ClumpRecord, order_time) == 0x18u);
static_assert(offsetof(ClumpRecord, pending_order) == 0x1cu);
static_assert(offsetof(ClumpRecord, timer) == 0x1eu);
static_assert(offsetof(ClumpRecord, pending_zone) == 0x20u);
static_assert(sizeof(ClumpRecord) == clump_stride);

struct PropRecord {
    std::byte pad0[0x74];
    std::int16_t next_clump_prop;
    std::byte pad76[0x22];
};
static_assert(offsetof(PropRecord, next_clump_prop) == 0x74u);
static_assert(sizeof(PropRecord) == prop_stride);

struct ScenarioHeader {
    std::byte pad0[0x1bc];
    std::uint32_t orders_data;
    std::byte pad1c0[0x84];
    std::uint32_t squads_data;
};
static_assert(offsetof(ScenarioHeader, orders_data) == 0x1bcu);
static_assert(offsetof(ScenarioHeader, squads_data) == 0x244u);

struct SquadRecord {
    std::byte pad0[0x24];
    std::uint8_t flags_byte;
    std::byte pad25[0x27];
    std::int16_t order_entry_index;
    std::byte pad4e[0x2e];
};
static_assert(offsetof(SquadRecord, flags_byte) == 0x24u);
static_assert(offsetof(SquadRecord, order_entry_index) == 0x4cu);
static_assert(sizeof(SquadRecord) == squad_stride);

struct GameTimeGlobals {
    std::byte pad0[0x08];
    std::uint32_t tick_count;
};
static_assert(offsetof(GameTimeGlobals, tick_count) == 0x08u);

enum class Access : unsigned {
    handle_arg_init,
    handle_arg_loop,
    clumps_ptr_loop,
    forced_order_arg_load,
    clumps_data_loop,
    forced_active_load,
    forced_cur_order_load,
    forced_scenario_ptr,
    forced_squads_data,
    forced_squad_flags_load,
    gametime_ptr_load,
    clump_order_store,
    clump_active_clear_store,
    gametime_tick_load,
    clump_order_time_store,
    clump_pending_clear_store,
    clump_timer_clear_store,
    apply_scenario_ptr,
    apply_squads_data,
    apply_order_entry_cmp,
    active_clump_tag_store,
    apply_order_entry_load,
    apply_orders_data_load,
    apply_order_script_load,
    eval_active_load,
    eval_cur_order_load,
    eval_pending_order_load,
    local_out_zone_init,
    eval_timer_cmp_load,
    eval_pending_zone_load,
    eval_delay_out_load,
    eval_timer_store,
    eval_zone_out_load,
    eval_pending_order_store,
    eval_pending_zone_store,
    eval_zone_immediate_load,
    apply_handle_reload,
    first_child_load,
    first_prop_load,
    props_ptr_loop,
    props_data_loop,
    prop_next_load,
    next_sibling_load,
    handle_arg_next_store,
    count,
};

template<class Memory, class Frame>
void update_clump_orders(Memory &memory, Frame &frame) {
    using enum Access;
    std::uint32_t clump_handle = memory.load32(handle_arg_init, frame.local(0x04u));
    frame.open_frame();
    if (!frame.initial_handle_valid(clump_handle)) {
        frame.finish_early();
        return;
    }

    frame.save_callee_regs();
    bool first_iteration = true;
    for (;;) {
        if (!first_iteration) {
            clump_handle = memory.load32(handle_arg_loop, frame.local(0x1cu));
        }
        first_iteration = false;

        const std::uint32_t clumps_arr = memory.load32(clumps_ptr_loop, ai_clumps_array_ptr);
        const std::uint32_t forced_order = memory.load32(forced_order_arg_load, frame.local(0x20u));
        const std::uint32_t clumps_data = memory.load32(clumps_data_loop, clumps_arr + offsetof(DataArray, data));
        const std::uint32_t clump = frame.compute_clump_and_init_prop_order(clump_handle, clumps_data, forced_order);

        bool do_eval = false;
        if (frame.has_forced_order()) {
            bool keep_existing = false;
            const std::uint32_t active = memory.load8(forced_active_load, clump + offsetof(ClumpRecord, order_active));
            if (frame.forced_order_active(active)) {
                const std::uint32_t cur_ord = memory.load16(
                    forced_cur_order_load, clump + offsetof(ClumpRecord, order_index));
                if (frame.forced_cur_order_valid(cur_ord)) {
                    const std::uint32_t scen = memory.load32(forced_scenario_ptr, scenario_ptr);
                    const std::uint32_t squads = memory.load32(
                        forced_squads_data, scen + offsetof(ScenarioHeader, squads_data));
                    const std::uint32_t sq_off = frame.scale_squad_eax(cur_ord);
                    const std::uint32_t sq_fl = memory.load8(
                        forced_squad_flags_load, sq_off + squads + offsetof(SquadRecord, flags_byte));
                    if (frame.squad_keeps_order(sq_fl)) {
                        keep_existing = true;
                    }
                }
            }

            if (keep_existing) {
                do_eval = true;
            } else {
                const std::uint32_t gt = memory.load32(gametime_ptr_load, game_time_globals_ptr);
                memory.store16(clump_order_store, clump + offsetof(ClumpRecord, order_index), forced_order);
                memory.store8(clump_active_clear_store, clump + offsetof(ClumpRecord, order_active), 0u);
                const std::uint32_t tick = memory.load32(gametime_tick_load, gt + offsetof(GameTimeGlobals, tick_count));
                memory.store32(clump_order_time_store, clump + offsetof(ClumpRecord, order_time), tick);
                frame.set_eax_minus_one_and_cmp_forced(forced_order);
                memory.store16(clump_pending_clear_store, clump + offsetof(ClumpRecord, pending_order), invalid_index16);
                memory.store16(clump_timer_clear_store, clump + offsetof(ClumpRecord, timer), invalid_index16);
                if (frame.forced_order_word_valid()) {
                    const std::uint32_t scen = memory.load32(apply_scenario_ptr, scenario_ptr);
                    const std::uint32_t squads = memory.load32(
                        apply_squads_data, scen + offsetof(ScenarioHeader, squads_data));
                    const std::uint32_t squad = frame.compute_forced_squad_ptr(forced_order, squads);
                    const std::uint32_t entry_idx = memory.load16(
                        apply_order_entry_cmp, squad + offsetof(SquadRecord, order_entry_index));
                    if (frame.order_entry_valid(entry_idx)) {
                        const std::uint32_t tag_val = frame.set_clump_tag_edi();
                        memory.store32(active_clump_tag_store, active_clump_tag_global, tag_val);
                        const std::uint32_t idx_sext = frame.sextend_order_entry_eax(
                            memory.load16(apply_order_entry_load, squad + offsetof(SquadRecord, order_entry_index)));
                        const std::uint32_t idx5 = frame.scale_order_entry_5(idx_sext);
                        const std::uint32_t orders = memory.load32(
                            apply_orders_data_load, scen + offsetof(ScenarioHeader, orders_data));
                        const std::uint32_t script_id = memory.load32(
                            apply_order_script_load, orders + idx5 * 8u + 0x24u);
                        frame.call_211690(script_id);
                    }
                }
                frame.set_propagated_order_to_forced();
            }
        } else {
            do_eval = true;
        }

        if (do_eval) {
            const std::uint32_t active = memory.load8(eval_active_load, clump + offsetof(ClumpRecord, order_active));
            if (frame.eval_order_active(active)) {
                const std::uint32_t cur_ord = memory.load16(
                    eval_cur_order_load, clump + offsetof(ClumpRecord, order_index));
                if (frame.eval_cur_order_valid(cur_ord)) {
                    frame.zero_eax();
                    const std::uint32_t pending = memory.load16(
                        eval_pending_order_load, clump + offsetof(ClumpRecord, pending_order));
                    frame.compare_pending_invalid(pending);
                    memory.store32(local_out_zone_init, frame.local(0x14u), invalid_handle);

                    bool apply_now = false;
                    std::uint32_t selected_order = pending;
                    if (frame.pending_order_is_invalid()) {
                        selected_order = frame.call_29a9e0(clump_handle);
                        if (frame.selected_order_valid(selected_order)) {
                            const std::uint32_t delay = memory.load16(eval_delay_out_load, frame.local(0x10u));
                            if (frame.delay_positive(delay)) {
                                memory.store16(eval_timer_store, clump + offsetof(ClumpRecord, timer), delay);
                                const std::uint32_t zone = memory.load16(eval_zone_out_load, frame.local(0x14u));
                                memory.store16(
                                    eval_pending_order_store, clump + offsetof(ClumpRecord, pending_order),
                                    selected_order);
                                memory.store16(eval_pending_zone_store, clump + offsetof(ClumpRecord, pending_zone), zone);
                                frame.set_propagated_order_invalid();
                            } else {
                                (void)memory.load32(eval_zone_immediate_load, frame.local(0x14u));
                                apply_now = true;
                            }
                        } else {
                            frame.set_propagated_order_invalid();
                        }
                    } else {
                        const std::uint32_t timer = memory.load16(eval_timer_cmp_load, clump + offsetof(ClumpRecord, timer));
                        if (frame.timer_still_positive(timer)) {
                            frame.set_propagated_order_invalid();
                        } else {
                            (void)memory.load16(eval_pending_zone_load, clump + offsetof(ClumpRecord, pending_zone));
                            apply_now = true;
                        }
                    }

                    if (apply_now) {
                        if (frame.apply_order_valid(selected_order)) {
                            const std::uint32_t cur_h = memory.load32(apply_handle_reload, frame.local(0x1cu));
                            frame.call_20b0f0(cur_h, selected_order);
                            if (frame.zone_word_valid()) {
                                frame.call_213d30();
                            }
                        } else {
                            frame.set_propagated_order_invalid();
                        }
                    }
                }
            }
        }

        // Recurse into first child clump
        const std::uint32_t first_child = memory.load32(first_child_load, clump + offsetof(ClumpRecord, first_child_clump));
        if (frame.has_child_clump(first_child)) {
            frame.recurse_child(first_child);
        }

        // Propagate order to linked props
        std::uint32_t prop_h = memory.load32(first_prop_load, clump + offsetof(ClumpRecord, first_prop));
        if (frame.has_props(prop_h)) {
            for (;;) {
                const std::uint32_t p_arr = memory.load32(props_ptr_loop, ai_props_array_ptr);
                const std::uint32_t p_data = memory.load32(props_data_loop, p_arr + offsetof(DataArray, data));
                const std::uint32_t prop_ptr = frame.prepare_and_call_20aea0(prop_h, p_data);
                prop_h = frame.sextend_next_prop(
                    memory.load16(prop_next_load, prop_ptr + offsetof(PropRecord, next_clump_prop)));
                if (!frame.more_props(prop_h)) break;
            }
        }

        const std::uint32_t next_sib = memory.load32(next_sibling_load, clump + offsetof(ClumpRecord, next_sibling_clump));
        frame.compare_next_sibling(next_sib);
        memory.store32(handle_arg_next_store, frame.local(0x1cu), next_sib);
        if (!frame.has_next_sibling()) break;
    }

    frame.finish_loop();
}

} // namespace halo2::native_ai_clump_order_update
