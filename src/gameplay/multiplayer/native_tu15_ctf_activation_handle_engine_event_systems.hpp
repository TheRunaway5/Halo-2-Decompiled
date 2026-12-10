#pragma once
// Pure native logic for CTF game-engine event dispatcher (0x0015F5E0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_activation_handle_engine_event {

inline constexpr std::uint32_t kGameTimeGlobalsAddr = 0x51df54u;
inline constexpr std::uint32_t kGameEngineGlobalsAddr = 0x4f63b8u;
inline constexpr std::uint32_t kGameEngineVtableTable = 0x56dfa0u;
inline constexpr std::uint32_t kGameGlobalsAddr = 0x4f3218u;
inline constexpr std::uint32_t kNotifyRoundChangeTarget = 0x15c840u;
inline constexpr std::uint32_t kResetPlayerRoundFlagsTarget = 0x15a500u;

struct GameTimeHeader {
    std::uint8_t pad0[0x8];
    std::uint32_t current_tick;
};
static_assert(offsetof(GameTimeHeader, current_tick) == 0x8u);

struct EngineEventGlobals {
    std::uint8_t pad0[0x70];
    std::uint32_t round_start_tick;
    std::uint8_t pad1[0xba0];
    std::uint32_t engine_type;
};
static_assert(offsetof(EngineEventGlobals, round_start_tick) == 0x70u);
static_assert(offsetof(EngineEventGlobals, engine_type) == 0xc14u);

namespace ctf_activation_handle_engine_event {

enum class Access : unsigned {
    game_time_r,
    current_tick_r,
    engine_globals_r,
    round_start_tick_w,
    engine_type_r,
    engine_ptr_r,
    game_globals_r,
    game_mode_dword_r,
    vtable_r,
    tail_fn_r,
};

enum class Outcome : unsigned {
    ignored_event,
    event3_tail,
    event1_return,
    event1_tail,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control, std::uint32_t event_code) {
    const std::uint32_t dec_code = control.dec_event(event_code);
    if (!control.is_zero()) {
        control.sub_event_two(dec_code);
        if (!control.is_zero()) {
            control.finish();
            return Outcome::ignored_event;
        }
        control.tail_notify_round_change();
        return Outcome::event3_tail;
    }
    const std::uint32_t gtime = memory.load32(Access::game_time_r, kGameTimeGlobalsAddr);
    const std::uint32_t tick = memory.load32(
        Access::current_tick_r, gtime + std::uint32_t(offsetof(GameTimeHeader, current_tick)));
    control.push_esi();
    const std::uint32_t eg = memory.load32(Access::engine_globals_r, kGameEngineGlobalsAddr);
    memory.store32(Access::round_start_tick_w, eg + std::uint32_t(offsetof(EngineEventGlobals, round_start_tick)), tick);
    control.call_reset_player_round_flags();
    const std::uint32_t etype = memory.load32(
        Access::engine_type_r, eg + std::uint32_t(offsetof(EngineEventGlobals, engine_type)));
    const std::uint32_t engine = memory.load32(Access::engine_ptr_r, kGameEngineVtableTable + etype * 4u);
    if (!control.test_engine_and_pop_esi(engine)) {
        control.finish();
        return Outcome::event1_return;
    }
    const std::uint32_t gg = memory.load32(Access::game_globals_r, kGameGlobalsAddr);
    const std::uint32_t mode = memory.load32(Access::game_mode_dword_r, gg + 0x180u);
    if (!control.is_mode_four_dword(mode)) {
        control.finish();
        return Outcome::event1_return;
    }
    const std::uint32_t vt = memory.load32(Access::vtable_r, engine);
    const std::uint32_t fn = memory.load32(Access::tail_fn_r, vt + 0xcu);
    control.tail_vtable_reset(fn);
    return Outcome::event1_tail;
}

} // namespace ctf_activation_handle_engine_event
} // namespace halo2::native_ctf_activation_handle_engine_event
