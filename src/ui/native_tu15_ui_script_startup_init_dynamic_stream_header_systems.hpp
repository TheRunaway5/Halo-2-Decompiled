#pragma once
// Pure native logic for dynamic stream header initializer (0x00084890).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_init_dynamic_stream_header {

inline constexpr std::uint32_t kResetDescriptorTarget = 0x848b0u;
inline constexpr std::uint32_t kDefaultStreamMode = 4u;

struct DynamicStreamHeader {
    std::uint8_t base_fields[0x2c];
    std::uint32_t combined_capacity;
    std::uint32_t primary_size;
    std::uint32_t secondary_size;
};
static_assert(offsetof(DynamicStreamHeader, combined_capacity) == 0x2cu);
static_assert(offsetof(DynamicStreamHeader, primary_size) == 0x30u);
static_assert(offsetof(DynamicStreamHeader, secondary_size) == 0x34u);

namespace ui_script_startup_init_dynamic_stream_header {

enum class Access : unsigned {
    combined_capacity_w,
    primary_size_w,
    secondary_size_w,
};

enum class Outcome : unsigned {
    initialized,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.call_reset_descriptor();
    const std::uint32_t header = control.header_ptr();
    const std::uint32_t primary = control.primary_size();
    const std::uint32_t secondary = control.secondary_size();
    const std::uint32_t combined = control.combine_sizes(primary, secondary);
    memory.store32(Access::combined_capacity_w,
                   header + std::uint32_t(offsetof(DynamicStreamHeader, combined_capacity)), combined);
    memory.store32(Access::primary_size_w,
                   header + std::uint32_t(offsetof(DynamicStreamHeader, primary_size)), primary);
    memory.store32(Access::secondary_size_w,
                   header + std::uint32_t(offsetof(DynamicStreamHeader, secondary_size)), secondary);
    control.finish();
    return Outcome::initialized;
}

} // namespace ui_script_startup_init_dynamic_stream_header
} // namespace halo2::native_ui_script_startup_init_dynamic_stream_header
