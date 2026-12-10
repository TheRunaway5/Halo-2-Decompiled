#pragma once
// Native game logic for AI actor behavior step advance, 1FB3C0.
// Resolves actor EAX in actors_table (0x5020C8, stride 0x888); when
// actor->state == 1 and actor->step_gate != 0, either advances
// actor->current_step (+0x53A) and invokes 0x1FB2A0 (returning AL = 1),
// or completes the sequence via 0x200A40(1) when actor->callback_flag (+0x538)
// is nonzero, or transitions actor->state to 4 and clears actor->flag_5d0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_actor_behavior_step_advance {

inline constexpr std::uint32_t actors_table_ptr_global = 0x5020c8u;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t actor_entry_stride = 0x888u;

inline constexpr std::uint32_t active_behavior_state = 1u;
inline constexpr std::uint32_t finished_behavior_state = 4u;
inline constexpr std::uint32_t step_start_target = 0x1fb2a0u;
inline constexpr std::uint32_t sequence_complete_target = 0x200a40u;

struct DatumTableHeader {
    std::uint8_t pad_00[0x44];
    std::uint32_t data_base;
};
static_assert(offsetof(DatumTableHeader, data_base) == 0x44u);

struct ActorBehaviorFields {
    std::uint8_t pad_000[0x504];
    std::uint16_t behavior_state;
    std::uint8_t pad_506[0x06];
    std::uint8_t step_gate;
    std::uint8_t pad_50d[0x2b];
    std::uint8_t completion_callback_flag;
    std::int8_t step_count;
    std::int8_t current_step;
    std::uint8_t pad_53b[0x95];
    std::uint8_t pending_flag;
};
static_assert(offsetof(ActorBehaviorFields, behavior_state) == 0x504u);
static_assert(offsetof(ActorBehaviorFields, step_gate) == 0x50cu);
static_assert(offsetof(ActorBehaviorFields, completion_callback_flag) == 0x538u);
static_assert(offsetof(ActorBehaviorFields, step_count) == 0x539u);
static_assert(offsetof(ActorBehaviorFields, current_step) == 0x53au);
static_assert(offsetof(ActorBehaviorFields, pending_flag) == 0x5d0u);

namespace ai_actor_behavior_step_advance {

enum class Access : unsigned {
    actors_table_read,
    actors_data_read,
    behavior_state_read,
    step_gate_read,
    current_step_read,
    step_count_read,
    current_step_write,
    completion_flag_read,
    pending_flag_callback_clear,
    behavior_state_finish_write,
    pending_flag_finish_clear,
};

enum class Outcome : unsigned {
    inactive_state,
    gate_clear,
    advanced_step,
    completed_with_callback,
    completed_to_state_four,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    const std::uint32_t table = memory.load32(Access::actors_table_read, actors_table_ptr_global);
    const std::uint32_t data_base = memory.load32(Access::actors_data_read,
        table + offsetof(DatumTableHeader, data_base));
    const std::uint32_t actor = frame.resolve_actor_and_clear_bl(data_base, datum_index_mask, actor_entry_stride);

    const std::uint32_t state = memory.load16(Access::behavior_state_read,
        actor + offsetof(ActorBehaviorFields, behavior_state));
    if (!frame.compare_state_active(state, active_behavior_state)) {
        frame.finish_zero_common();
        return Outcome::inactive_state;
    }

    const std::uint32_t gate = memory.load8(Access::step_gate_read,
        actor + offsetof(ActorBehaviorFields, step_gate));
    if (frame.compare_byte_zero(gate)) {
        frame.finish_zero_common();
        return Outcome::gate_clear;
    }

    (void)memory.load8(Access::current_step_read, actor + offsetof(ActorBehaviorFields, current_step));
    (void)memory.load8(Access::step_count_read, actor + offsetof(ActorBehaviorFields, step_count));
    if (frame.has_next_step()) {
        const std::uint8_t next_step = frame.increment_step();
        memory.store8(Access::current_step_write, actor + offsetof(ActorBehaviorFields, current_step), next_step);
        frame.call_step_start_and_finish_one(step_start_target);
        return Outcome::advanced_step;
    }

    const std::uint32_t cb_flag = memory.load8(Access::completion_flag_read,
        actor + offsetof(ActorBehaviorFields, completion_callback_flag));
    if (!frame.compare_byte_zero(cb_flag)) {
        frame.call_sequence_complete(sequence_complete_target);
        memory.store8(Access::pending_flag_callback_clear,
            frame.actor_ptr() + offsetof(ActorBehaviorFields, pending_flag), frame.zero_bl());
        frame.finish_zero_callback();
        return Outcome::completed_with_callback;
    }

    memory.store16(Access::behavior_state_finish_write,
        actor + offsetof(ActorBehaviorFields, behavior_state), finished_behavior_state);
    memory.store8(Access::pending_flag_finish_clear,
        actor + offsetof(ActorBehaviorFields, pending_flag), frame.zero_bl());
    frame.finish_zero_common();
    return Outcome::completed_to_state_four;
}

} // namespace ai_actor_behavior_step_advance
} // namespace halo2::native_ai_actor_behavior_step_advance
