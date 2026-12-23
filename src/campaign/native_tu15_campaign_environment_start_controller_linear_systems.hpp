#pragma once
// Pure native domain logic for starting linear environment controller transition (137BF0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_environment_start_controller_linear {

inline constexpr std::uint32_t kGameTimeGlobalsPtrAddr = 0x51df54u;
inline constexpr std::uint32_t kFindControllerTarget = 0x137800u;

struct EnvControllerState {
    std::uint32_t current_value;
    std::uint32_t start_value;
    std::uint32_t target_value;
    std::uint32_t start_time;
    std::uint32_t current_time;
    std::uint32_t end_time;
    std::uint32_t accumulated_offset;
    std::uint8_t flags;
    std::uint8_t pad_1d[3];
};
static_assert(sizeof(EnvControllerState) == 0x20u);
static_assert(offsetof(EnvControllerState, flags) == 0x1cu);

namespace campaign_environment_start_controller_linear {

enum class Access : unsigned {
    local_idx_init_w,
    time_globals_ptr_r,
    time_init_flag_r,
    time_ticks_r,
    time_tick_len_r,
    ctrl_flags_r,
    ctrl_cur_val_r,
    ctrl_start_time_w,
    ctrl_cur_time_w,
    arg_duration_r,
    ctrl_flags_w,
    ctrl_start_val_w,
    ctrl_target_val_w,
    ctrl_end_time_w,
    ctrl_accum_w,
    local_idx_ret_r,
};

enum class Outcome : unsigned {
    controller_not_found,
    started_zero_time,
    started_game_time,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t idx_slot = adapter.enter_and_slot_addr();
    memory.store32(Access::local_idx_init_w, idx_slot, 0xffffffffu);
    const std::uint32_t ctrl = adapter.call_find_controller();
    Outcome out = Outcome::controller_not_found;
    if (!adapter.is_zero32(ctrl)) {
        const std::uint32_t tglob = memory.load32(Access::time_globals_ptr_r, kGameTimeGlobalsPtrAddr);
        const bool has_time_ptr = !adapter.test_time_ptr_and_zero_xmm1(tglob);
        bool used_game_time = false;
        if (has_time_ptr) {
            const std::uint8_t inited = memory.load8(Access::time_init_flag_r, tglob);
            if (!adapter.is_zero8_cmp(inited)) {
                const std::uint32_t ticks = memory.load32(Access::time_ticks_r, tglob + 8u);
                const std::uint32_t tlen = memory.load32(Access::time_tick_len_r, tglob + 4u);
                adapter.compute_game_time(ticks, tlen);
                used_game_time = true;
            }
        }
        if (!used_game_time) {
            adapter.set_zero_time();
        }
        const std::uint8_t flags = memory.load8(Access::ctrl_flags_r, ctrl + offsetof(EnvControllerState, flags));
        const std::uint32_t cur_val = memory.load32(Access::ctrl_cur_val_r, ctrl + offsetof(EnvControllerState, current_value));
        const std::uint8_t new_flags = adapter.set_linear_flags(flags);
        const std::uint32_t t0 = adapter.xmm0_bits();
        memory.store32(Access::ctrl_start_time_w, ctrl + offsetof(EnvControllerState, start_time), t0);
        memory.store32(Access::ctrl_cur_time_w, ctrl + offsetof(EnvControllerState, current_time), t0);
        const std::uint32_t dur = memory.load32(Access::arg_duration_r, adapter.esp_off(8u));
        const std::uint32_t t_end = adapter.add_duration_to_xmm0(dur);
        memory.store8(Access::ctrl_flags_w, ctrl + offsetof(EnvControllerState, flags), new_flags);
        memory.store32(Access::ctrl_start_val_w, ctrl + offsetof(EnvControllerState, start_value), cur_val);
        memory.store32(Access::ctrl_target_val_w, ctrl + offsetof(EnvControllerState, target_value), adapter.xmm2_bits());
        memory.store32(Access::ctrl_end_time_w, ctrl + offsetof(EnvControllerState, end_time), t_end);
        memory.store32(Access::ctrl_accum_w, ctrl + offsetof(EnvControllerState, accumulated_offset), adapter.xmm1_bits());
        out = used_game_time ? Outcome::started_game_time : Outcome::started_zero_time;
    }
    memory.load32(Access::local_idx_ret_r, adapter.esp_off(0u));
    adapter.finish();
    return out;
}

} // namespace campaign_environment_start_controller_linear
} // namespace halo2::native_campaign_environment_start_controller_linear
