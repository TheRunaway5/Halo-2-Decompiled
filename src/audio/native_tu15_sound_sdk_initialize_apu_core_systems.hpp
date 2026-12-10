#pragma once
// Pure native logic for DirectSound MCPX APU core initialization (0x00389378).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_initialize_apu_core {

inline constexpr std::uint32_t kInitApuHwTarget = 0x38ec8bu;
inline constexpr std::uint32_t kInitMappingPoolTarget = 0x38a37cu;
inline constexpr std::uint32_t kInitDpcImportAddr = 0x41b70cu;
inline constexpr std::uint32_t kInitTimerImportAddr = 0x41b708u;
inline constexpr std::uint32_t kGetIntVectorImportAddr = 0x41b7a8u;
inline constexpr std::uint32_t kInitInterruptImportAddr = 0x41b7b4u;
inline constexpr std::uint32_t kConnectInterruptImportAddr = 0x41b7b0u;
inline constexpr std::uint32_t kRegisterShutdownImportAddr = 0x41b670u;
inline constexpr std::uint32_t kEnableInterruptsTarget = 0x38e53du;
inline constexpr std::uint32_t kSetHeadroomDefaultTarget = 0x388d73u;
inline constexpr std::uint32_t kInitMixBinHeadroomTarget = 0x388daau;
inline constexpr std::uint32_t kDpcCallback1Addr = 0x38918cu;
inline constexpr std::uint32_t kDpcCallback2Addr = 0x38901du;
inline constexpr std::uint32_t kIsrCallbackAddr = 0x38936cu;
inline constexpr std::uint32_t kShutdownCallbackAddr = 0x389029u;
inline constexpr std::uint32_t kInterruptObjAddr = 0x3912d8u;
inline constexpr std::uint32_t kMmioInterruptStatusReg = 0xfe801000u;
inline constexpr std::uint32_t kHresultFail = 0x80004005u;

struct McpxApuInitLayout {
    std::uint8_t pad0[0x8];
    std::uint32_t hw_base;
    std::uint8_t pad1[0x54];
    std::uint32_t mapping_pool;
    std::uint8_t pad2[0x464];
    std::uint32_t dpc_primary;
    std::uint8_t pad3[0x1c];
    std::uint32_t timer_obj;
    std::uint8_t pad4[0x24];
    std::uint32_t dpc_secondary;
    std::uint8_t pad5[0x18];
    std::uint32_t shutdown_entry;
};
static_assert(offsetof(McpxApuInitLayout, hw_base) == 0x8u);
static_assert(offsetof(McpxApuInitLayout, mapping_pool) == 0x60u);
static_assert(offsetof(McpxApuInitLayout, dpc_primary) == 0x4c8u);
static_assert(offsetof(McpxApuInitLayout, timer_obj) == 0x4e8u);
static_assert(offsetof(McpxApuInitLayout, dpc_secondary) == 0x510u);
static_assert(offsetof(McpxApuInitLayout, shutdown_entry) == 0x52cu);

namespace sound_sdk_initialize_apu_core {

enum class Access : unsigned {
    init_dpc_fn_r,
    init_timer_fn_r,
    get_vec_fn_r,
    irql_local_r,
    init_int_fn_r,
    conn_int_fn_r,
    mmio_int_clear_w,
    shutdown_cb_w,
    reg_shutdown_fn_r,
};

enum class Outcome : unsigned {
    hw_init_failed,
    pool_init_failed,
    connect_interrupt_failed,
    initialized_ok,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t apu = control.prolog();
    const std::uint32_t hw = apu + std::uint32_t(offsetof(McpxApuInitLayout, hw_base));
    Outcome outcome = Outcome::initialized_ok;

    if (control.init_hw_failed()) {
        outcome = Outcome::hw_init_failed;
    } else if (control.init_pool_failed(apu + std::uint32_t(offsetof(McpxApuInitLayout, mapping_pool)))) {
        outcome = Outcome::pool_init_failed;
    } else {
        const std::uint32_t init_dpc = memory.load32(Access::init_dpc_fn_r, kInitDpcImportAddr);
        control.call_init_dpc1(init_dpc, apu);
        control.prepare_init_timer(apu);
        const std::uint32_t init_timer = memory.load32(Access::init_timer_fn_r, kInitTimerImportAddr);
        control.call_init_timer(init_timer);
        control.call_init_dpc2(init_dpc, apu);
        control.prepare_get_vector();
        const std::uint32_t get_vec = memory.load32(Access::get_vec_fn_r, kGetIntVectorImportAddr);
        const std::uint32_t vec = control.call_get_vector(get_vec);
        control.push_int_tail_args();
        const std::uint32_t irql = memory.load32(Access::irql_local_r, control.esp() + 0x18u);
        control.push_int_head_args(irql, vec, apu);
        const std::uint32_t init_int = memory.load32(Access::init_int_fn_r, kInitInterruptImportAddr);
        control.call_init_interrupt(init_int);
        control.push_connect_arg();
        const std::uint32_t conn_int = memory.load32(Access::conn_int_fn_r, kConnectInterruptImportAddr);
        const std::uint32_t connected = control.call_connect_interrupt(conn_int);
        if (control.test_zero8(connected)) {
            control.set_fail_hr();
            outcome = Outcome::connect_interrupt_failed;
        }
        if (!control.hr_failed()) {
            control.prepare_enable_int(hw);
            memory.store32(Access::mmio_int_clear_w, kMmioInterruptStatusReg, 0xffffffffu);
            control.call_enable_int();
            const std::uint32_t shut_slot = control.prepare_shutdown(apu);
            memory.store32(Access::shutdown_cb_w, shut_slot, kShutdownCallbackAddr);
            const std::uint32_t reg_shut = memory.load32(Access::reg_shutdown_fn_r, kRegisterShutdownImportAddr);
            control.call_register_shutdown(reg_shut);
            control.call_headroom_default(apu);
        }
    }

    control.zero_ebx();
    for (;;) {
        if (control.hr_failed()) break;
        if (!control.step_mixbin_init(apu)) break;
    }
    control.finish();
    return outcome;
}

} // namespace sound_sdk_initialize_apu_core
} // namespace halo2::native_sound_sdk_initialize_apu_core
