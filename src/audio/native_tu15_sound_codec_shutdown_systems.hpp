#pragma once
// Native TU1.5 sound codec shutdown and teardown (38F3D4).
// Raises IRQL (run_383d70), disconnects global interrupt object 0x391208 via
// IAT 0x41B7DC if active, removes queued DPC (+0x1C, type 0x13) via IAT
// 0x41B7F0 and bitwise-inverts its type word, unregisters shutdown callback
// (+0x0C) via IAT 0x41B670 if active, tears down both channels (0..1) via
// 0x38F395, and lowers IRQL (run_383d92).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_codec_shutdown {

inline constexpr std::uint32_t global_interrupt_obj_global = 0x391208u;
inline constexpr std::uint32_t ke_disconnect_int_iat_global = 0x41b7dcu;
inline constexpr std::uint32_t ke_remove_dpc_iat_global = 0x41b7f0u;
inline constexpr std::uint32_t hal_register_shutdown_iat_global = 0x41b670u;
inline constexpr std::uint32_t irql_raise_target = 0x383d70u;
inline constexpr std::uint32_t irql_lower_target = 0x383d92u;
inline constexpr std::uint32_t channel_teardown_target = 0x38f395u;
inline constexpr std::uint16_t dpc_object_type_id = 0x13u;
inline constexpr std::uint32_t channel_count = 2u;

struct CodecObjectLayout {
    std::byte pad_00[0x0cu];
    std::uint32_t shutdown_reg_fn; // +0x0C
    std::byte pad_10[0x0cu];
    std::uint16_t dpc_type;        // +0x1C
};
static_assert(offsetof(CodecObjectLayout, shutdown_reg_fn) == 0x0cu);
static_assert(offsetof(CodecObjectLayout, dpc_type) == 0x1cu);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_codec_shutdown {
    enum class Access : unsigned {
        local_lock_clear_write,
        global_int_check_read,
        ke_disconnect_int_iat_read,
        global_int_clear_write,
        dpc_type_check_read,
        ke_remove_dpc_iat_read,
        dpc_type_invert_read,
        dpc_type_invert_write,
        shutdown_reg_check_read,
        hal_shutdown_iat_read,
        shutdown_reg_clear_write,
    };

    enum class Outcome : unsigned {
        all_inactive,
        disconnected_interrupt_only,
        removed_dpc_only,
        unregistered_shutdown_only,
        full_teardown,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t codec_ptr) {
        using enum Access;

        frame.prologue(codec_ptr);
        memory.store32(local_lock_clear_write, frame.local_lock_raised_addr(), 0u);
        frame.call_irql_raise();

        bool did_int = false;
        const std::uint32_t int_val = memory.load32(global_int_check_read, global_interrupt_obj_global);
        if (frame.is_nonzero(int_val)) {
            frame.push_global_int();
            const std::uint32_t target = memory.load32(ke_disconnect_int_iat_read, ke_disconnect_int_iat_global);
            frame.call_disconnect_int(target);
            memory.store32(global_int_clear_write, global_interrupt_obj_global, 0u);
            did_int = true;
        }

        frame.push_esi();
        bool did_dpc = false;
        const std::uint32_t dpc_ptr = frame.set_esi(at(codec_ptr, offsetof(CodecObjectLayout, dpc_type)));
        const std::uint32_t dpc_type = memory.load16(dpc_type_check_read, dpc_ptr);
        if (frame.is_dpc_active(dpc_type)) {
            frame.push_esi_arg(dpc_ptr);
            const std::uint32_t target = memory.load32(ke_remove_dpc_iat_read, ke_remove_dpc_iat_global);
            frame.call_remove_dpc(target);
            const std::uint32_t cur_type = memory.load16(dpc_type_invert_read, dpc_ptr);
            memory.store16(dpc_type_invert_write, dpc_ptr, (~cur_type) & 0xffffu);
            did_dpc = true;
        }

        bool did_shut = false;
        const std::uint32_t shut_ptr = frame.set_esi(at(codec_ptr, offsetof(CodecObjectLayout, shutdown_reg_fn)));
        const std::uint32_t shut_val = memory.load32(shutdown_reg_check_read, shut_ptr);
        if (frame.is_nonzero(shut_val)) {
            frame.push_shutdown_args(shut_ptr);
            const std::uint32_t target = memory.load32(hal_shutdown_iat_read, hal_register_shutdown_iat_global);
            frame.call_unregister_shutdown(target);
            memory.store32(shutdown_reg_clear_write, shut_ptr, 0u);
            did_shut = true;
        }

        frame.pop_esi();
        for (std::uint32_t idx = 0u;;) {
            frame.call_channel_teardown(codec_ptr, idx);
            if (!frame.advance_channel(idx)) {
                break;
            }
        }

        frame.call_irql_lower();
        frame.finish();

        const unsigned count = unsigned(did_int) + unsigned(did_dpc) + unsigned(did_shut);
        if (count == 0u) return Outcome::all_inactive;
        if (count == 3u) return Outcome::full_teardown;
        if (did_int && !did_dpc && !did_shut) return Outcome::disconnected_interrupt_only;
        if (!did_int && did_dpc && !did_shut) return Outcome::removed_dpc_only;
        if (!did_int && !did_dpc && did_shut) return Outcome::unregistered_shutdown_only;
        return Outcome::full_teardown;
    }
};

} // namespace halo2::native_sound_codec_shutdown
