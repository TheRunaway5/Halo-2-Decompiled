#pragma once
// Native TU1.5 multiplayer end-of-game countdown initializer (13B4A0).
// Starts the post-match tick timer from tick_rate * end_delay_seconds (x87 fistp).
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_completion_begin_mp_end {

struct GameGlobalsLayout {
    std::uint8_t pad0[0x1128];
    std::uint8_t mp_end_started;
    std::uint8_t mp_end_flag_clear;
    std::uint8_t pad1[2];
    std::uint32_t mp_end_ticks;
};
static_assert(offsetof(GameGlobalsLayout, mp_end_started) == 0x1128u);
static_assert(offsetof(GameGlobalsLayout, mp_end_flag_clear) == 0x1129u);
static_assert(offsetof(GameGlobalsLayout, mp_end_ticks) == 0x112cu);

struct GameTimeLayout {
    std::uint16_t pad0;
    std::int16_t tick_rate;
};
static_assert(offsetof(GameTimeLayout, tick_rate) == 0x2u);

inline constexpr std::uint32_t kGameGlobalsPtr = 0x4f3218u;
inline constexpr std::uint32_t kGameTimePtr = 0x51df54u;
inline constexpr std::uint32_t kEndDelaySecondsConst = 0x46a2b8u;

struct campaign_completion_begin_mp_end {
    enum class Access : unsigned {
        game_globals_read,
        started_flag_read,
        game_time_ptr_read,
        started_flag_write,
        tick_rate_read,
        delay_const_read,
        stack_float_write,
        stack_float_read,
        stack_int_write,
        stack_int_read,
        mp_ticks_write,
        clear_flag_write,
    };

    enum class Outcome : unsigned {
        already_started,
        started_countdown,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t globals = memory.load32(game_globals_read, kGameGlobalsPtr);
        const std::uint8_t started = std::uint8_t(memory.load8(started_flag_read, globals + offsetof(GameGlobalsLayout, mp_end_started)));
        port.enter_frame();
        if (!port.check_not_started(started)) {
            port.leave_frame();
            return Outcome::already_started;
        }
        const std::uint32_t time_ptr = memory.load32(game_time_ptr_read, kGameTimePtr);
        memory.store8(started_flag_write, globals + offsetof(GameGlobalsLayout, mp_end_started), 1u);
        const std::uint16_t raw_rate = std::uint16_t(memory.load16(tick_rate_read, time_ptr + offsetof(GameTimeLayout, tick_rate)));
        port.convert_tick_rate(raw_rate);
        const std::uint32_t scale_bits = memory.load32(delay_const_read, kEndDelaySecondsConst);
        const std::uint32_t prod_bits = port.multiply_delay(scale_bits);
        memory.store32(stack_float_write, port.esp(), prod_bits);
        const std::uint32_t reload_bits = memory.load32(stack_float_read, port.esp());
        const std::uint32_t spilled = port.push_and_spill_int(reload_bits);
        memory.store32(stack_int_write, port.esp() + 4u, spilled);
        port.pop_x87();
        const std::uint32_t ticks = memory.load32(stack_int_read, port.esp() + 4u);
        memory.store32(mp_ticks_write, globals + offsetof(GameGlobalsLayout, mp_end_ticks), ticks);
        memory.store8(clear_flag_write, globals + offsetof(GameGlobalsLayout, mp_end_flag_clear), 0u);
        port.leave_frame();
        return Outcome::started_countdown;
    }
};

} // namespace halo2::native_campaign_completion_begin_mp_end
