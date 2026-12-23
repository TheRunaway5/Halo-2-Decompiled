#pragma once
// Pure native logic for bounded string formatter with null termination (0x0011F390).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_format_bounded_string {

inline constexpr std::uint32_t kVsnprintfTarget = 0x32ba80u;
inline constexpr std::uint32_t kVsnprintfArgBytes = 0x10u;

struct FormatStringArgs {
    std::uint32_t return_addr;
    std::uint32_t format_ptr;
    std::uint32_t first_vararg;
};
static_assert(offsetof(FormatStringArgs, format_ptr) == 0x4u);
static_assert(offsetof(FormatStringArgs, first_vararg) == 0x8u);

namespace ui_script_startup_format_bounded_string {

enum class Access : unsigned {
    format_arg_r,
    null_terminator_w,
};

enum class Outcome : unsigned {
    formatted,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t esp_entry = control.stack_ptr();
    const std::uint32_t fmt = memory.load32(
        Access::format_arg_r, esp_entry + std::uint32_t(offsetof(FormatStringArgs, format_ptr)));
    const std::uint32_t varargs = esp_entry + std::uint32_t(offsetof(FormatStringArgs, first_vararg));
    control.call_vsnprintf(fmt, varargs);
    const std::uint32_t term_addr = control.buffer_base() + control.buffer_capacity() - 1u;
    memory.store8(Access::null_terminator_w, term_addr, 0u);
    control.finish();
    return Outcome::formatted;
}

} // namespace ui_script_startup_format_bounded_string
} // namespace halo2::native_ui_script_startup_format_bounded_string
