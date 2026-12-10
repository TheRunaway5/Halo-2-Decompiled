#pragma once
// Native TU1.5 AI squad order-transition evaluator (29A9E0).
// Pure systems logic: walks a squad's order transition list (0x74 count, 0x78
// array of 0x14-byte TransitionRecord entries), calls 29AAA0 per transition,
// and on match captures the target order, writes the optional zone output
// (0xFFFF when zone_flag==0 else zone_flag+0x6E), and converts delay seconds
// into tick count via FISTP into the optional delay output.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_order_transition_eval {

inline constexpr std::uint32_t scenario_ptr = 0x4ecc20u;
inline constexpr std::uint32_t game_time_globals_ptr = 0x51df54u;
inline constexpr std::uint32_t frame_size = 0x08u;
inline constexpr std::uint32_t squad_stride = 0x7cu;
inline constexpr std::uint32_t transition_stride = 0x14u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t zone_bias = 0x6eu;

struct ScenarioHeader {
    std::byte pad0[0x244];
    std::uint32_t squads;
};
static_assert(offsetof(ScenarioHeader, squads) == 0x244u);

struct GameTimeGlobals {
    std::byte pad0[0x02];
    std::int16_t tick_rate;
};
static_assert(offsetof(GameTimeGlobals, tick_rate) == 0x02u);

struct SquadRecord {
    std::byte pad0[0x74];
    std::int32_t transition_count;
    std::uint32_t transitions_ptr;
};
static_assert(offsetof(SquadRecord, transition_count) == 0x74u);
static_assert(offsetof(SquadRecord, transitions_ptr) == 0x78u);
static_assert(sizeof(SquadRecord) == squad_stride);

struct TransitionRecord {
    std::int16_t target_order;
    std::byte pad2[0x02];
    std::uint32_t delay_seconds_f32;
    std::uint16_t zone_flag;
    std::byte pada[0x0a];
};
static_assert(offsetof(TransitionRecord, target_order) == 0x00u);
static_assert(offsetof(TransitionRecord, delay_seconds_f32) == 0x04u);
static_assert(offsetof(TransitionRecord, zone_flag) == 0x08u);
static_assert(sizeof(TransitionRecord) == transition_stride);

enum class Access : unsigned {
    scenario_ptr_load,
    scenario_squads_load,
    squad_trans_cnt_init_load,
    squad_trans_ptr_load,
    arg_a_load,
    arg_b_load,
    out_zone_ptr_load,
    trans_target_order_load,
    trans_zone_flag_load,
    out_zone_store,
    out_delay_ptr_load,
    game_time_ptr_load,
    game_time_rate_load,
    trans_delay_f32_load,
    local_delay_f32_store,
    local_delay_fld_load,
    local_delay_i32_store,
    local_delay_i16_load,
    out_delay_store,
    squad_trans_cnt_loop_load,
    count,
};

template<class Memory, class Frame>
void eval_order_transitions(Memory &memory, Frame &frame) {
    using enum Access;
    frame.open_frame_and_save_regs();
    frame.sextend_squad_idx();
    const std::uint32_t scen = memory.load32(scenario_ptr_load, scenario_ptr);
    const std::uint32_t sq_off = frame.scale_squad();
    const std::uint32_t squads = memory.load32(scenario_squads_load, scen + offsetof(ScenarioHeader, squads));
    const std::uint32_t cnt_init = memory.load32(
        squad_trans_cnt_init_load, sq_off + squads + offsetof(SquadRecord, transition_count));
    const std::uint32_t squad = frame.add_squad_base_and_init_loop(sq_off, squads);

    if (frame.has_transitions(cnt_init)) {
        std::uint32_t idx = frame.zero_eax_and_save_edi();
        for (;;) {
            const std::uint32_t trans_arr = memory.load32(
                squad_trans_ptr_load, squad + offsetof(SquadRecord, transitions_ptr));
            const std::uint32_t trans_off = frame.scale_transition_idx(idx);
            const std::uint32_t arg_a = memory.load32(arg_a_load, frame.local(0x1cu));
            frame.push_arg_a(arg_a);
            (void)memory.load32(arg_b_load, frame.local(0x24u));
            const std::uint32_t trans = frame.set_trans_ptr_edi(trans_arr, trans_off);
            if (frame.call_eval_transition()) {
                const std::uint32_t out_zone = memory.load32(out_zone_ptr_load, frame.local(0x28u));
                frame.test_out_ptr(out_zone);
                (void)memory.load16(trans_target_order_load, trans + offsetof(TransitionRecord, target_order));
                if (frame.out_zone_nonnull()) {
                    const std::uint32_t zf = memory.load16(
                        trans_zone_flag_load, trans + offsetof(TransitionRecord, zone_flag));
                    memory.store16(out_zone_store, out_zone, frame.compute_zone_output(zf));
                }
                const std::uint32_t out_delay = memory.load32(out_delay_ptr_load, frame.local(0x24u));
                if (frame.out_delay_nonnull(out_delay)) {
                    const std::uint32_t gt = memory.load32(game_time_ptr_load, game_time_globals_ptr);
                    const std::uint32_t tr = frame.sextend_tick_rate(
                        memory.load16(game_time_rate_load, gt + offsetof(GameTimeGlobals, tick_rate)));
                    const std::uint32_t d_f32 = memory.load32(
                        trans_delay_f32_load, trans + offsetof(TransitionRecord, delay_seconds_f32));
                    memory.store32(local_delay_f32_store, frame.local(0x10u), frame.scale_delay_ticks(tr, d_f32));
                    frame.x87_push_f32(memory.load32(local_delay_fld_load, frame.local(0x10u)));
                    memory.store32(local_delay_i32_store, frame.local(0x14u), frame.x87_spill_i32_pop());
                    const std::uint32_t d16 = memory.load16(local_delay_i16_load, frame.local(0x14u));
                    memory.store16(out_delay_store, out_delay, d16);
                }
            }

            const std::uint32_t cnt_cur = memory.load32(
                squad_trans_cnt_loop_load, squad + offsetof(SquadRecord, transition_count));
            idx = frame.step_loop_idx(cnt_cur);
            if (!frame.loop_continue()) break;
        }
        frame.restore_edi();
    }

    frame.finish();
}

} // namespace halo2::native_ai_order_transition_eval
