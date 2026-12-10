#pragma once
// Native TU1.5 Havok rigid-body deactivation predicate wrapper (1D9B70).
// Calls run_1d9bc0(body) to test whether gameplay overrides keep the body
// awake; if so writes 0 to *out_bool_ptr, otherwise delegates to Havok's
// high-frequency deactivator run_31e690(body, &local_bool, step_info) and
// copies the resulting byte to *out_bool_ptr.
#include <cstdint>

namespace halo2::native_physics_deactivation_check {

inline constexpr std::uint32_t gameplay_override_target = 0x1d9bc0u;
inline constexpr std::uint32_t havok_deactivator_target = 0x31e690u;
inline constexpr std::uint32_t stack_cleanup_bytes = 8u;

struct physics_deactivation_check {
    enum class Access : unsigned {
        override_local_zero_write,
        override_local_zero_read,
        override_out_ptr_read,
        override_out_byte_write,
        step_info_arg_read,
        havok_result_byte_read,
        havok_out_ptr_read,
        havok_out_byte_write,
    };

    enum class Outcome : unsigned {
        prevented_by_gameplay,
        delegated_to_havok,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t body) {
        using enum Access;

        frame.enter_frame(body);
        const std::uint32_t prevent = frame.call_gameplay_override(body);
        if (frame.test_al_nonzero(prevent)) {
            const std::uint32_t scratch_addr = frame.override_scratch_addr();
            memory.store8(override_local_zero_write, scratch_addr, 0u);
            const std::uint32_t val = memory.load8(override_local_zero_read, scratch_addr);
            const std::uint32_t out_ptr = memory.load32(override_out_ptr_read, frame.out_ptr_arg_addr());
            memory.store8(override_out_byte_write, out_ptr, val & 0xffu);
            frame.finish_override();
            return Outcome::prevented_by_gameplay;
        }

        const std::uint32_t step_info = memory.load32(step_info_arg_read, frame.step_info_arg_addr());
        const std::uint32_t result_ptr = frame.call_havok_deactivator(body, step_info);
        const std::uint32_t val = memory.load8(havok_result_byte_read, result_ptr);
        const std::uint32_t out_ptr = memory.load32(havok_out_ptr_read, frame.out_ptr_arg_addr());
        memory.store8(havok_out_byte_write, out_ptr, val & 0xffu);
        frame.finish_havok();
        return Outcome::delegated_to_havok;
    }
};

} // namespace halo2::native_physics_deactivation_check
