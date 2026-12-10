#pragma once
// Native TU1.5 Havok vehicle auxiliary object factory (305140).
// Pure logic: establishes the SEH frame on fs:[0], allocates a 0x40-byte
// Havok object via allocator vtable[4] at 0x48C938 (tag 0x1A), initializes
// memSizeAndFlags (0x40), constructs base class via 0x2F3620, installs the
// derived vtable (0x41D070), restores fs:[0], and returns the new instance.
#include <cstddef>
#include <cstdint>

namespace halo2::native_havok_aux_object_create {

inline constexpr std::uint32_t seh_handler_addr = 0x37ee6bu;
inline constexpr std::uint32_t seh_initial_state = 0xffffffffu;
inline constexpr std::uint32_t allocator_ptr_global = 0x48c938u;
inline constexpr std::uint32_t alloc_class_arg = 0x1au;
inline constexpr std::uint32_t alloc_size_bytes = 0x40u;
inline constexpr std::uint16_t object_size_header = 0x40u;
inline constexpr std::uint32_t base_ctor_target = 0x2f3620u;
inline constexpr std::uint32_t derived_vtable_addr = 0x41d070u;
inline constexpr std::uint32_t alloc_vtable_slot_offset = 0x10u;
inline constexpr std::uint32_t epilogue_esp_add = 0x10u;

struct AllocatorVtable {
    std::uint8_t reserved[0x10];
    std::uint32_t alloc_fn;
};
static_assert(offsetof(AllocatorVtable, alloc_fn) == 0x10u);

struct HavokAuxObject {
    std::uint32_t vtable_ptr;
    std::uint16_t mem_size;
    std::uint16_t ref_count;
};
static_assert(offsetof(HavokAuxObject, vtable_ptr) == 0x0u);
static_assert(offsetof(HavokAuxObject, mem_size) == 0x4u);

namespace havok_aux_object_create {

enum class Access : unsigned {
    seh_prev_read,
    seh_head_install_write,
    allocator_ptr_read,
    allocator_vtable_read,
    allocator_fn_read,
    obj_mem_size_write,
    local_obj_save_write,
    arg_init_param_read,
    seh_state_zero_write,
    seh_saved_prev_read,
    obj_vtable_write,
    seh_head_restore_write,
};

enum class Outcome : unsigned {
    created,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.push_seh_prologue(seh_initial_state, seh_handler_addr);
    const std::uint32_t prev_seh = memory.load32(seh_prev_read, frame.fs_base_val());
    frame.push_prev_seh(prev_seh);
    memory.store32(seh_head_install_write, frame.fs_base_val(), frame.esp_off(0u));
    frame.push_ecx();
    const std::uint32_t alloc_mgr = memory.load32(allocator_ptr_read, allocator_ptr_global);
    const std::uint32_t vtbl = memory.load32(allocator_vtable_read, alloc_mgr);
    frame.push_alloc_args(alloc_class_arg, alloc_size_bytes);
    const std::uint32_t alloc_fn = memory.load32(allocator_fn_read, vtbl + offsetof(AllocatorVtable, alloc_fn));
    const std::uint32_t obj = frame.call_allocator(alloc_fn);

    memory.store16(obj_mem_size_write, obj + offsetof(HavokAuxObject, mem_size), object_size_header);
    memory.store32(local_obj_save_write, frame.esp_off(4u), obj);
    const std::uint32_t param = memory.load32(arg_init_param_read, frame.esp_off(0x24u));
    frame.push_ctor_arg_and_set_this(param, obj);
    memory.store32(seh_state_zero_write, frame.esp_off(0x14u), 0u);
    frame.call_base_ctor(base_ctor_target);

    const std::uint32_t saved_seh = memory.load32(seh_saved_prev_read, frame.esp_off(8u));
    memory.store32(obj_vtable_write, obj + offsetof(HavokAuxObject, vtable_ptr), derived_vtable_addr);
    frame.set_result_and_pop_esi(obj);
    memory.store32(seh_head_restore_write, frame.fs_base_val(), saved_seh);
    frame.finish(epilogue_esp_add);
    return Outcome::created;
}

} // namespace havok_aux_object_create
} // namespace halo2::native_havok_aux_object_create
