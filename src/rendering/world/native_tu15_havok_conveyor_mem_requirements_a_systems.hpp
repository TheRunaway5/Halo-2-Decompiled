#pragma once
// Native TU1.5 Havok conveyor memory requirements wrapper A (31F740).
// Pure logic: delegates to base contact memory requirements (325E90) and adds
// 0x28 extra bytes to runtime_bytes (+0x8).
#include <cstddef>
#include <cstdint>

namespace halo2::native_havok_conveyor_mem_requirements_a {

inline constexpr std::uint32_t extra_runtime_bytes = 0x28u;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

struct ConstraintMemoryInfo {
    std::uint32_t reserved0;
    std::uint32_t reserved4;
    std::uint32_t runtime_bytes;
};
static_assert(offsetof(ConstraintMemoryInfo, runtime_bytes) == 0x8u);

namespace havok_conveyor_mem_requirements_a {

enum class Access : unsigned {
    arg_out_ptr_read,
    runtime_bytes_read,
    runtime_bytes_write,
};

enum class Outcome : unsigned {
    computed,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.push_esi();
    const std::uint32_t out = memory.load32(arg_out_ptr_read, frame.esp_off(0x8u));
    frame.call_base_mem_req(out);
    const std::uint32_t base_rt = memory.load32(runtime_bytes_read, out + offsetof(ConstraintMemoryInfo, runtime_bytes));
    const std::uint32_t total_rt = frame.add_extra_runtime(base_rt, extra_runtime_bytes);
    memory.store32(runtime_bytes_write, out + offsetof(ConstraintMemoryInfo, runtime_bytes), total_rt);
    frame.finish();
    return Outcome::computed;
}

} // namespace havok_conveyor_mem_requirements_a
} // namespace halo2::native_havok_conveyor_mem_requirements_a
