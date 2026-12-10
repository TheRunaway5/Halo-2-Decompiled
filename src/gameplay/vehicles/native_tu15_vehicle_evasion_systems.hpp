#pragma once
// Native TU1.5 vehicle evasion event notify, entered at B3350
// (source_vehicle_evasion_tu15_generated.cpp): checks the network mode byte at
// [0x4F3218]+0x0C against 4. When mode == 4, dispatches B18B0(arg0, edx=0) and
// returns early if AL == 0; otherwise dispatches B1900(0, &local_handle) to
// resolve the target handle. On continuation, dispatches B8050 with the global
// timestamp at 0x4DB78C and event payload (type 0x14, count 1, size 4).
//
//   vehicle_evasion::notify   B3350([ESP+4] = arg0, [ESP+8] = arg1)  RET 8
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_vehicle_evasion {
using native_object_update::at;

inline constexpr std::uint32_t game_mode_globals_addr = 0x4f3218u;
inline constexpr std::uint32_t event_context_global = 0x4db78cu;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint8_t mode_client_check = 0x4u;

inline constexpr std::uint32_t resolve_target_call = 0xb1900u;
inline constexpr std::uint32_t client_gate_call = 0xb18b0u;
inline constexpr std::uint32_t send_event_call = 0xb8050u;

struct GameModeGlobalsLayout {
    std::uint8_t pad0[0xcu];
    std::uint8_t mode_byte;
};
static_assert(offsetof(GameModeGlobalsLayout, mode_byte) == 0xcu);

namespace vehicle_evasion {
enum class Access {
    mode_globals_ptr,
    mode_byte,
    arg0_load,
    local_init_store,
    local_reload,
    arg1_load,
    event_context_load,
    payload_slot_store,
};

enum class Outcome {
    non_mode4_sent,
    mode4_rejected,
    mode4_sent,
};

template<class Memory, class Frame>
Outcome notify(Memory &memory, Frame &frame) {
    using enum Access;
    frame.push_local_slot();
    const std::uint32_t globals = memory.load32(mode_globals_ptr, game_mode_globals_addr);
    const std::uint32_t mode = memory.load8(mode_byte, at(globals, offsetof(GameModeGlobalsLayout, mode_byte)));
    const std::uint32_t arg0 = memory.load32(arg0_load, frame.arg0_addr());
    memory.store32(local_init_store, frame.local_slot_addr(), invalid_handle);

    bool mode4 = ((mode & 0xffu) == mode_client_check);
    if (!mode4) {
        frame.call_resolve_target();
        (void)memory.load32(local_reload, frame.local_slot_addr());
    } else {
        if (!frame.call_client_gate(arg0)) {
            return Outcome::mode4_rejected;
        }
    }

    const std::uint32_t arg1 = memory.load32(arg1_load, frame.arg1_addr());
    const std::uint32_t ctx = memory.load32(event_context_load, event_context_global);
    frame.push_event_context(ctx);
    memory.store32(payload_slot_store, frame.payload_slot_addr(), arg1);
    frame.call_send_event();
    return mode4 ? Outcome::mode4_sent : Outcome::non_mode4_sent;
}
} // namespace vehicle_evasion
} // namespace halo2::native_vehicle_evasion
