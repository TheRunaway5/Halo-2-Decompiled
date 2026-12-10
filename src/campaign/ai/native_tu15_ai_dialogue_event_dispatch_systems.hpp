#pragma once
// Native TU1.5 AI dialogue event dispatcher (213D30).
// Pure systems logic: checks AI dialogue enabled flag (ai_globals+0x20), mute
// timer (+0x22 <= 0), scenario dialogue globals (0x4ECC1C), non-empty block
// list (+0xC8 > 0), valid tag datum (+0xCC->+0x64 != -1), and non-null tag
// data (0x4F0414), then gathers candidates (214EA0), selects one (217370), and
// dispatches the vocalization (215390).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_dialogue_event_dispatch {

inline constexpr std::uint32_t ai_globals_ptr = 0x5020a8u;
inline constexpr std::uint32_t scenario_dialogue_globals_ptr = 0x4ecc1cu;
inline constexpr std::uint32_t tag_instances_ptr = 0x4f0414u;
inline constexpr std::uint32_t game_time_globals_ptr = 0x51df54u;

inline constexpr std::uint32_t frame_size = 0x7d8u;
inline constexpr std::uint32_t max_candidates = 0x64u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t invalid_index16 = 0xffffu;

struct AiGlobals {
    std::byte pad0[0x20];
    std::uint8_t dialogue_enabled;
    std::byte pad21[0x01];
    std::int16_t dialogue_mute_timer;
};
static_assert(offsetof(AiGlobals, dialogue_enabled) == 0x20u);
static_assert(offsetof(AiGlobals, dialogue_mute_timer) == 0x22u);

struct ScenarioDialogueGlobals {
    std::byte pad0[0xc8];
    std::int32_t block_count;
    std::uint32_t blocks_ptr;
};
static_assert(offsetof(ScenarioDialogueGlobals, block_count) == 0xc8u);
static_assert(offsetof(ScenarioDialogueGlobals, blocks_ptr) == 0xccu);

struct DialogueBlock {
    std::byte pad0[0x64];
    std::uint32_t tag_datum;
};
static_assert(offsetof(DialogueBlock, tag_datum) == 0x64u);

struct GameTimeGlobals {
    std::byte pad0[0x08];
    std::uint32_t tick_count;
};
static_assert(offsetof(GameTimeGlobals, tick_count) == 0x08u);

enum class Access : unsigned {
    ai_globals_load,
    dialogue_enabled_load,
    local_result_init_store,
    dialogue_mute_timer_load,
    scen_dialogue_ptr_load,
    local_count_init_store,
    dialogue_block_cnt_load,
    dialogue_blocks_ptr_load,
    dialogue_tag_datum_load,
    tag_instances_load,
    tag_data_ptr_load,
    arg4_load,
    arg0_load,
    arg3_load,
    arg2_load,
    arg1_load,
    local_count_after_gather_load,
    game_time_ptr_load,
    game_time_tick_load,
    arg5_load,
    local_result_true_store,
    local_result_return_load,
    count,
};

template<class Memory, class Frame>
void dispatch_dialogue_event(Memory &memory, Frame &frame) {
    using enum Access;
    frame.open_frame();
    const std::uint32_t aig = memory.load32(ai_globals_load, ai_globals_ptr);
    const std::uint32_t enabled = memory.load8(dialogue_enabled_load, aig + offsetof(AiGlobals, dialogue_enabled));
    frame.zero_ecx_and_cmp_enabled(enabled);
    memory.store8(local_result_init_store, frame.local(0x03u), 0u);
    if (!frame.dialogue_is_enabled()) {
        const std::uint32_t res = memory.load8(local_result_return_load, frame.local(0x03u));
        frame.finish(res);
        return;
    }

    const std::uint32_t mute = memory.load16(dialogue_mute_timer_load, aig + offsetof(AiGlobals, dialogue_mute_timer));
    if (!frame.dialogue_not_muted(mute)) {
        const std::uint32_t res = memory.load8(local_result_return_load, frame.local(0x03u));
        frame.finish(res);
        return;
    }

    const std::uint32_t sdg = memory.load32(scen_dialogue_ptr_load, scenario_dialogue_globals_ptr);
    frame.compare_sdg_zero(sdg);
    memory.store32(local_count_init_store, frame.local(0x04u), 0u);
    if (!frame.sdg_nonnull()) {
        const std::uint32_t res = memory.load8(local_result_return_load, frame.local(0x03u));
        frame.finish(res);
        return;
    }

    const std::uint32_t blk_cnt = memory.load32(
        dialogue_block_cnt_load, sdg + offsetof(ScenarioDialogueGlobals, block_count));
    if (!frame.block_count_positive(blk_cnt)) {
        const std::uint32_t res = memory.load8(local_result_return_load, frame.local(0x03u));
        frame.finish(res);
        return;
    }

    const std::uint32_t blocks = memory.load32(
        dialogue_blocks_ptr_load, sdg + offsetof(ScenarioDialogueGlobals, blocks_ptr));
    const std::uint32_t tag_datum = memory.load32(
        dialogue_tag_datum_load, blocks + offsetof(DialogueBlock, tag_datum));
    if (!frame.tag_datum_valid(tag_datum)) {
        const std::uint32_t res = memory.load8(local_result_return_load, frame.local(0x03u));
        frame.finish(res);
        return;
    }

    const std::uint32_t tags = memory.load32(tag_instances_load, tag_instances_ptr);
    const std::uint32_t tag_off = frame.scale_tag_datum_and_save_ebp(tag_datum);
    const std::uint32_t tag_data = memory.load32(tag_data_ptr_load, tag_off + tags + 0x08u);
    if (frame.tag_data_nonnull(tag_data)) {
        const std::uint32_t arg4 = memory.load32(arg4_load, frame.local(0x7f0u));
        frame.save_ebx();
        const std::uint32_t arg0 = memory.load32(arg0_load, frame.local(0x7e4u));
        frame.save_esi_edi_and_push_count_ptr();
        const std::uint32_t arg3 = memory.load32(arg3_load, frame.local(0x7fcu));
        frame.push_cap_and_entries_ptr();
        const std::uint32_t arg2 = memory.load32(arg2_load, frame.local(0x800u));
        frame.push_arg4(arg4);
        const std::uint32_t arg1 = memory.load32(arg1_load, frame.local(0x800u));
        frame.call_gather_candidates(arg0, arg1, arg2, arg3, tag_data);

        (void)memory.load32(local_count_after_gather_load, frame.local(0x14u));
        const std::uint32_t chosen = frame.call_select_candidate();
        if (frame.candidate_chosen(chosen)) {
            const std::uint32_t gt = memory.load32(game_time_ptr_load, game_time_globals_ptr);
            const std::uint32_t tick = memory.load32(game_time_tick_load, gt + offsetof(GameTimeGlobals, tick_count));
            frame.push_count_ptr_for_dispatch();
            const std::uint32_t arg5 = memory.load32(arg5_load, frame.local(0x804u));
            if (frame.call_dispatch_vocalization(chosen, arg5, arg0, tick, tag_data)) {
                memory.store8(local_result_true_store, frame.local(0x13u), 1u);
            }
        }
        frame.restore_edi_esi_ebx();
    }

    frame.restore_ebp();
    const std::uint32_t res = memory.load8(local_result_return_load, frame.local(0x03u));
    frame.finish(res);
}

} // namespace halo2::native_ai_dialogue_event_dispatch
