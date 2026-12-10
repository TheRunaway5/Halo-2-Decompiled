#pragma once
// Native TU1.5 workshop camera-start script builtin (2B27B0).
// Evaluates macro arguments via 0x212010; when non-null, reads the two camera
// parameters, invokes 0x16EDD0(arg0, arg1, -1, -1), and publishes 0 via 0x211DA0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_workshop_camera_start {

inline constexpr std::uint32_t hs_function_table_global = 0x480c00u;
inline constexpr std::uint32_t hs_eval_args_target = 0x212010u;
inline constexpr std::uint32_t camera_start_target = 0x16edd0u;
inline constexpr std::uint32_t hs_return_target = 0x211da0u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;

struct HsFunctionDefLayout {
    std::byte pad_00[0x0cu];
    std::int16_t param_count; // +0x0c
    std::uint8_t param_types; // +0x0e
};
static_assert(offsetof(HsFunctionDefLayout, param_count) == 0x0cu);
static_assert(offsetof(HsFunctionDefLayout, param_types) == 0x0eu);

struct CameraStartArgsLayout {
    std::uint32_t first_arg;  // +0x00
    std::uint32_t second_arg; // +0x04
};
static_assert(offsetof(CameraStartArgsLayout, first_arg) == 0x00u);
static_assert(offsetof(CameraStartArgsLayout, second_arg) == 0x04u);

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}
inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct workshop_camera_start {
    enum class Access : unsigned {
        fn_index_arg,
        fn_def_ptr_read,
        eval_flag_arg,
        thread_index_arg,
        param_count_read,
        camera_arg_1_read,
        camera_arg_0_read,
    };

    enum class Outcome : unsigned {
        no_args,
        started_camera,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t fn_idx = widen16(memory.load16(fn_index_arg, frame.fn_index_arg_addr()));
        const std::uint32_t fn_def = memory.load32(fn_def_ptr_read, hs_function_table_global + fn_idx * 4u);
        const std::uint32_t eval_flag = memory.load32(eval_flag_arg, frame.eval_flag_arg_addr());
        frame.push_esi();
        const std::uint32_t thread_idx = memory.load32(thread_index_arg, frame.thread_index_arg_addr());
        frame.push_eval_flag_and_types(eval_flag, at(fn_def, offsetof(HsFunctionDefLayout, param_types)));
        const std::uint32_t param_count = widen16(memory.load16(
            param_count_read, at(fn_def, offsetof(HsFunctionDefLayout, param_count))));

        const std::uint32_t args_ptr = frame.call_eval_args(
            at(fn_def, offsetof(HsFunctionDefLayout, param_types)), param_count, thread_idx);
        if (!frame.test_nonzero(args_ptr)) {
            frame.finish_no_args();
            return Outcome::no_args;
        }

        frame.push_ebx();
        const std::uint32_t arg1 = memory.load32(
            camera_arg_1_read, at(args_ptr, offsetof(CameraStartArgsLayout, second_arg)));
        const std::uint32_t arg0 = memory.load32(
            camera_arg_0_read, at(args_ptr, offsetof(CameraStartArgsLayout, first_arg)));
        (void)arg0;
        (void)arg1;
        frame.call_camera_start_and_return(thread_idx);
        return Outcome::started_camera;
    }
};

} // namespace halo2::native_workshop_camera_start
