#pragma once
// Pure native logic for vector constructor iterator (0x00020650).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_construct_array_elements {

inline constexpr std::uint32_t kStackCleanupBytes = 16u;

struct ArrayCtorFrame {
    std::uint32_t return_addr;
    std::uint32_t array_base;
    std::uint32_t element_stride;
    std::uint32_t element_count;
    std::uint32_t constructor_fn;
};
static_assert(offsetof(ArrayCtorFrame, array_base) == 0x4u);
static_assert(offsetof(ArrayCtorFrame, element_stride) == 0x8u);
static_assert(offsetof(ArrayCtorFrame, element_count) == 0xcu);
static_assert(offsetof(ArrayCtorFrame, constructor_fn) == 0x10u);

namespace ui_script_startup_construct_array_elements {

enum class Access : unsigned {
    count_r,
    ctor_r,
    stride_r,
    base_r,
};

enum class Outcome : unsigned {
    empty_or_negative,
    single_element,
    multiple_elements,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t count = memory.load32(
        Access::count_r, control.stack_ptr() + std::uint32_t(offsetof(ArrayCtorFrame, element_count)));
    if (control.decrement_count_negative(count)) {
        control.finish_empty();
        return Outcome::empty_or_negative;
    }
    control.push_saved_ctor();
    const std::uint32_t ctor = memory.load32(
        Access::ctor_r, control.stack_ptr() + std::uint32_t(offsetof(ArrayCtorFrame, constructor_fn)) + 4u);
    control.push_saved_stride();
    const std::uint32_t stride = memory.load32(
        Access::stride_r, control.stack_ptr() + std::uint32_t(offsetof(ArrayCtorFrame, element_stride)) + 8u);
    control.push_saved_base();
    const std::uint32_t base = memory.load32(
        Access::base_r, control.stack_ptr() + std::uint32_t(offsetof(ArrayCtorFrame, array_base)) + 12u);
    control.begin_loop(ctor, stride, base);
    std::uint32_t iterations = 0u;
    do {
        control.invoke_element_ctor();
        ++iterations;
    } while (control.advance_and_continue());
    control.finish_constructed();
    return (iterations > 1u) ? Outcome::multiple_elements : Outcome::single_element;
}

} // namespace ui_script_startup_construct_array_elements
} // namespace halo2::native_ui_script_startup_construct_array_elements
