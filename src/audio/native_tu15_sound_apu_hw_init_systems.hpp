#pragma once
// Native TU1.5 sound APU hardware register initialization (38E8C9).
// Programs MCPX APU setup MMIO registers (0xFE801004..0xFE802000), calls
// run_38e75b (FIFO config), programs DSP/mixer channel MMIO registers
// (0xFE801104..0xFE801158), invokes setup helpers 0x38E574(0), 0x38E5AB(1),
// 0x38E5AB(2), 0x38E606(4), and returns 0.
#include <cstdint>

namespace halo2::native_sound_apu_hw_init {

inline constexpr std::uint32_t apu_fifo_config_target = 0x38e75bu;
inline constexpr std::uint32_t apu_helper_574_target = 0x38e574u;
inline constexpr std::uint32_t apu_helper_5ab_target = 0x38e5abu;
inline constexpr std::uint32_t apu_state_ctrl_target = 0x38e606u;

inline constexpr std::uint32_t reg_1004 = 0xfe801004u;
inline constexpr std::uint32_t reg_1100 = 0xfe801100u;
inline constexpr std::uint32_t reg_2000 = 0xfe802000u;
inline constexpr std::uint32_t reg_1500 = 0xfe801500u;
inline constexpr std::uint32_t reg_1504 = 0xfe801504u;
inline constexpr std::uint32_t reg_1508 = 0xfe801508u;
inline constexpr std::uint32_t reg_150c = 0xfe80150cu;
inline constexpr std::uint32_t reg_1104 = 0xfe801104u;
inline constexpr std::uint32_t reg_1108 = 0xfe801108u;
inline constexpr std::uint32_t reg_111c = 0xfe80111cu;
inline constexpr std::uint32_t reg_1124 = 0xfe801124u;
inline constexpr std::uint32_t reg_1138 = 0xfe801138u;
inline constexpr std::uint32_t reg_1158 = 0xfe801158u;
inline constexpr std::uint32_t reg_112c = 0xfe80112cu;
inline constexpr std::uint32_t reg_1130 = 0xfe801130u;
inline constexpr std::uint32_t reg_1140 = 0xfe801140u;
inline constexpr std::uint32_t reg_1144 = 0xfe801144u;
inline constexpr std::uint32_t reg_1150 = 0xfe801150u;
inline constexpr std::uint32_t reg_1154 = 0xfe801154u;

inline constexpr std::uint32_t val_1004 = 0xd8u;
inline constexpr std::uint32_t val_1100 = 0x88u;
inline constexpr std::uint32_t val_1504 = 0x8000u;
inline constexpr std::uint32_t val_1508 = 0x800040u;
inline constexpr std::uint32_t val_1104 = 0xffu;
inline constexpr std::uint32_t val_1108 = 0x3fu;
inline constexpr std::uint32_t val_111c = 0x7fu;
inline constexpr std::uint32_t val_1124 = 0x1fffu;
inline constexpr std::uint32_t val_1138 = 0x7ffu;
inline constexpr std::uint32_t val_1158 = 0x20u;
inline constexpr std::uint32_t val_base_addr = 0x8000000u;

struct sound_apu_hw_init {
    enum class Access : unsigned {
        w_1004, w_1100, w_2000, w_1500, w_1504, w_1508, w_150c,
        w_1104, w_1108, w_111c, w_1124, w_1138, w_1158,
        w_112c, w_1130, w_1140, w_1144, w_1150, w_1154,
    };

    enum class Outcome : unsigned {
        initialized,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t self_in) {
        using enum Access;

        memory.store32(w_1004, reg_1004, val_1004);
        memory.store32(w_1100, reg_1100, val_1100);
        const std::uint32_t z = frame.zero_edx();
        memory.store32(w_2000, reg_2000, z);
        memory.store32(w_1500, reg_1500, z);
        memory.store32(w_1504, reg_1504, val_1504);
        frame.push_esi();
        memory.store32(w_1508, reg_1508, val_1508);
        memory.store32(w_150c, reg_150c, z);

        const std::uint32_t live_edx = frame.call_fifo_config(self_in);

        memory.store32(w_1104, reg_1104, val_1104);
        memory.store32(w_1108, reg_1108, val_1108);
        memory.store32(w_111c, reg_111c, val_111c);
        memory.store32(w_1124, reg_1124, val_1124);
        memory.store32(w_1138, reg_1138, val_1138);
        memory.store32(w_1158, reg_1158, val_1158);
        memory.store32(w_112c, reg_112c, live_edx);
        const std::uint32_t base_v = frame.load_eax_base();
        memory.store32(w_1130, reg_1130, base_v);
        memory.store32(w_1140, reg_1140, live_edx);
        memory.store32(w_1144, reg_1144, base_v);
        memory.store32(w_1150, reg_1150, live_edx);

        frame.prepare_574(live_edx, self_in);
        memory.store32(w_1154, reg_1154, base_v);

        frame.call_helpers_and_finish(self_in);
        return Outcome::initialized;
    }
};

} // namespace halo2::native_sound_apu_hw_init
