#pragma once
// Native TU1.5 Havok conveyor contact constraint memory requirements (325E90).
// Pure logic: computes jacobian/solver/runtime buffer sizes and schema counts
// from contact count at [ECX + 0x94] into a ConstraintMemoryInfo output struct,
// adding an extra friction/conveyor row when contact count >= 2 (signed).
#include <cstddef>
#include <cstdint>

namespace halo2::native_havok_conveyor_mem_requirements_base {

inline constexpr std::uint32_t initial_runtime_bytes = 0x18u;
inline constexpr std::uint32_t jacobian_base_bytes = 0x80u;
inline constexpr std::uint32_t row_shift = 0x4u;
inline constexpr std::uint32_t extra_row_threshold = 0x2u;
inline constexpr std::uint32_t runtime_base_bytes = 0x2cu;
inline constexpr std::uint32_t extra_solver_bytes = 0x20u;
inline constexpr std::uint32_t extra_runtime_bytes = 0x4u;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

struct ContactConstraintData {
    std::uint8_t reserved[0x94];
    std::uint32_t contact_count;
};
static_assert(offsetof(ContactConstraintData, contact_count) == 0x94u);

struct ConstraintMemoryInfo {
    std::uint32_t jacobian_bytes;
    std::uint32_t solver_bytes;
    std::uint32_t runtime_bytes;
    std::uint32_t schema_count;
};
static_assert(offsetof(ConstraintMemoryInfo, jacobian_bytes) == 0x0u);
static_assert(offsetof(ConstraintMemoryInfo, solver_bytes) == 0x4u);
static_assert(offsetof(ConstraintMemoryInfo, runtime_bytes) == 0x8u);
static_assert(offsetof(ConstraintMemoryInfo, schema_count) == 0xcu);

namespace havok_conveyor_mem_requirements_base {

enum class Access : unsigned {
    arg_out_ptr_read,
    init_jacobian_write,
    init_solver_write,
    init_schema_write,
    init_runtime_write,
    contact_count_read,
    jacobian_write,
    solver_write,
    runtime_write,
    schema_write,
    extra_solver_write,
    extra_runtime_write,
    extra_schema_write,
};

enum class Outcome : unsigned {
    below_two_contacts,
    two_or_more_contacts,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t out = memory.load32(arg_out_ptr_read, frame.esp_off(0x4u));
    frame.zero_edx();
    memory.store32(init_jacobian_write, out + offsetof(ConstraintMemoryInfo, jacobian_bytes), 0u);
    memory.store32(init_solver_write, out + offsetof(ConstraintMemoryInfo, solver_bytes), 0u);
    memory.store32(init_schema_write, out + offsetof(ConstraintMemoryInfo, schema_count), 0u);
    memory.store32(init_runtime_write, out + offsetof(ConstraintMemoryInfo, runtime_bytes), initial_runtime_bytes);

    const std::uint32_t self = frame.self_ptr();
    const std::uint32_t count = memory.load32(contact_count_read, self + offsetof(ContactConstraintData, contact_count));
    const std::uint32_t jac = frame.compute_jacobian_and_push_esi(count);
    memory.store32(jacobian_write, out + offsetof(ConstraintMemoryInfo, jacobian_bytes), jac);

    std::uint32_t solver = 0u, runtime = 0u, schema = 0u;
    const bool add_extra = frame.compute_base_rows(count, solver, runtime, schema);
    memory.store32(solver_write, out + offsetof(ConstraintMemoryInfo, solver_bytes), solver);
    memory.store32(runtime_write, out + offsetof(ConstraintMemoryInfo, runtime_bytes), runtime);
    memory.store32(schema_write, out + offsetof(ConstraintMemoryInfo, schema_count), schema);

    if (add_extra) {
        frame.add_extra_row(solver, runtime, schema);
        memory.store32(extra_solver_write, out + offsetof(ConstraintMemoryInfo, solver_bytes), solver);
        memory.store32(extra_runtime_write, out + offsetof(ConstraintMemoryInfo, runtime_bytes), runtime);
        memory.store32(extra_schema_write, out + offsetof(ConstraintMemoryInfo, schema_count), schema);
    }

    frame.finish();
    return add_extra ? Outcome::two_or_more_contacts : Outcome::below_two_contacts;
}

} // namespace havok_conveyor_mem_requirements_base
} // namespace halo2::native_havok_conveyor_mem_requirements_base
