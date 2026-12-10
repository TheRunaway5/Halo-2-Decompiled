#pragma once
// Native TU1.5 workshop script builtin cinematic_set_title_delayed (2B3620).
// Looks up the HS function definition at 0x480C00[fn_index], evaluates its
// arguments via 0x212010, and if non-null invokes run_13ecc0(title_index, delay)
// and completes the script call via 0x211DA0(0, thread_index).
#include <cstddef>
#include <cstdint>

namespace halo2::native_workshop_title_delayed {

inline constexpr std::uint32_t hs_function_table_global = 0x480c00u;
inline constexpr std::uint32_t hs_eval_args_target = 0x212010u;
inline constexpr std::uint32_t title_activate_target = 0x13ecc0u;
inline constexpr std::uint32_t hs_return_target = 0x211da0u;
inline constexpr std::uint32_t stack_cleanup_bytes = 12u;

struct HsFunctionDefLayout {
    std::byte pad_00[0x0cu];
    std::int16_t param_count;  // +0x0C
    std::uint8_t param_types;  // +0x0E
};
static_assert(offsetof(HsFunctionDefLayout, param_count) == 0x0cu);
static_assert(offsetof(HsFunctionDefLayout, param_types) == 0x0eu);

struct TitleDelayedParamsLayout {
    std::uint16_t title_index; // +0x00
    std::uint16_t pad_02;
    std::uint32_t delay_bits;  // +0x04
};
static_assert(offsetof(TitleDelayedParamsLayout, title_index) == 0x00u);
static_assert(offsetof(TitleDelayedParamsLayout, delay_bits) == 0x04u);

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}
inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct workshop_title_delayed {
    enum class Access : unsigned {
        fn_index_arg,
        fn_def_ptr_read,
        eval_flag_arg,
        thread_index_arg,
        param_count_read,
        delay_param_read,
        title_param_read,
    };

    enum class Outcome : unsigned {
        eval_null,
        title_dispatched,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t fn_idx = widen16(memory.load16(fn_index_arg, frame.fn_index_arg_addr()));
        const std::uint32_t fn_def = memory.load32(fn_def_ptr_read, hs_function_table_global + fn_idx * 4u);
        const std::uint32_t eval_flag = memory.load32(eval_flag_arg, frame.eval_flag_arg_addr());
        frame.push_esi();
        const std::uint32_t thread_idx = memory.load32(thread_index_arg, frame.thread_index_arg_addr());
        frame.push_eval_flag(eval_flag);
        const std::uint32_t param_types = frame.compute_param_types(
            at(fn_def, offsetof(HsFunctionDefLayout, param_types)));
        const std::uint32_t param_count = widen16(
            memory.load16(param_count_read, at(fn_def, offsetof(HsFunctionDefLayout, param_count))));
        const std::uint32_t params = frame.call_eval_args(param_types, param_count, thread_idx);
        if (!frame.test_params_nonnull(params)) {
            frame.finish();
            return Outcome::eval_null;
        }

        const std::uint32_t delay_bits = memory.load32(
            delay_param_read, at(params, offsetof(TitleDelayedParamsLayout, delay_bits)));
        frame.zero_edx();
        const std::uint32_t title_word = memory.load16(
            title_param_read, at(params, offsetof(TitleDelayedParamsLayout, title_index)));
        frame.call_title_activate(delay_bits, title_word);
        frame.call_hs_return(thread_idx);
        frame.finish();
        return Outcome::title_dispatched;
    }
};

} // namespace halo2::native_workshop_title_delayed
