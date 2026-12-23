#pragma once
// Pure native logic for datum array allocation & initialization (0x0016E3D0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_allocate_datum_array {

inline constexpr std::uint32_t kInitDatumArrayTarget = 0x16e450u;
inline constexpr std::uint32_t kHeaderAndGuardBytes = 0x4bu;
inline constexpr std::uint32_t kStackCleanupBytes = 12u;
inline constexpr std::uint8_t kDynamicFlagBit = 0x4u;

struct DatumArrayArgs {
    std::uint32_t return_addr;
    std::uint32_t name_ptr;
    std::uint32_t element_size;
    std::uint32_t align_shift;
};
static_assert(offsetof(DatumArrayArgs, name_ptr) == 0x4u);
static_assert(offsetof(DatumArrayArgs, element_size) == 0x8u);
static_assert(offsetof(DatumArrayArgs, align_shift) == 0xcu);

struct DatumArrayHeader {
    std::uint8_t prefix[0x2a];
    std::uint8_t flags;
};
static_assert(offsetof(DatumArrayHeader, flags) == 0x2au);

namespace ui_script_startup_allocate_datum_array {

enum class Access : unsigned {
    allocator_vtable_r,
    elem_size_arg_r,
    align_arg_r,
    alloc_fn_r,
    name_arg_r,
    elem_size_arg2_r,
    header_flags_r,
    header_flags_w,
};

enum class Outcome : unsigned {
    alloc_failed,
    allocated_and_initialized,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t max_count = control.enter();
    const std::uint32_t vtable = memory.load32(Access::allocator_vtable_r, control.allocator_ptr());
    control.prepare_elem_size_mul(max_count);
    const std::uint32_t elem_size = memory.load32(Access::elem_size_arg_r, control.stack_ptr() + 0xcu);
    control.multiply_payload(elem_size);
    const std::uint32_t align_shift = memory.load32(Access::align_arg_r, control.stack_ptr() + 0x14u);
    control.compute_total_bytes_and_push(max_count, align_shift);
    const std::uint32_t alloc_fn = memory.load32(Access::alloc_fn_r, vtable);
    const std::uint32_t array_ptr = control.call_allocator(alloc_fn);
    if (!control.is_allocated(array_ptr)) {
        control.finish(array_ptr);
        return Outcome::alloc_failed;
    }
    const std::uint32_t name_ptr = memory.load32(Access::name_arg_r, control.stack_ptr() + 0x10u);
    control.push_allocator_and_name(name_ptr);
    const std::uint32_t elem_size_again = memory.load32(Access::elem_size_arg2_r, control.stack_ptr() + 0x1cu);
    control.call_init_datum_array(array_ptr, elem_size_again, align_shift);
    const std::uint32_t flags_addr = array_ptr + std::uint32_t(offsetof(DatumArrayHeader, flags));
    const std::uint32_t old_flags = memory.load8(Access::header_flags_r, flags_addr);
    const std::uint32_t next_flags = control.or_dynamic_flag(old_flags);
    memory.store8(Access::header_flags_w, flags_addr, next_flags);
    control.finish(array_ptr);
    return Outcome::allocated_and_initialized;
}

} // namespace ui_script_startup_allocate_datum_array
} // namespace halo2::native_ui_script_startup_allocate_datum_array
