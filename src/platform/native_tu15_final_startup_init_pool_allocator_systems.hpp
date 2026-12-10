#pragma once
// Pure TU1.5 startup 16-byte aligned pool allocator descriptor init (149680).
#include <cstddef>
#include <cstdint>

namespace halo2::native_final_startup_init_pool_allocator {

struct PoolAllocatorDescriptorLayout {
    std::uint32_t vtable_ptr;
    std::uint32_t ref_count;
    std::uint32_t lock_a;
    std::uint32_t lock_b;
    std::uint32_t lock_c;
    std::uint32_t owner_id;
    std::uint32_t buffer_base;
    std::uint32_t buffer_size;
    std::uint32_t used_bytes;
};
static_assert(offsetof(PoolAllocatorDescriptorLayout, vtable_ptr) == 0x0u);
static_assert(offsetof(PoolAllocatorDescriptorLayout, ref_count) == 0x4u);
static_assert(offsetof(PoolAllocatorDescriptorLayout, owner_id) == 0x14u);
static_assert(offsetof(PoolAllocatorDescriptorLayout, buffer_base) == 0x18u);
static_assert(offsetof(PoolAllocatorDescriptorLayout, buffer_size) == 0x1cu);
static_assert(offsetof(PoolAllocatorDescriptorLayout, used_bytes) == 0x20u);

inline constexpr std::uint32_t buffer_base_addr = 0x51df44u;
inline constexpr std::uint32_t initialized_flag_addr = 0x51df48u;
inline constexpr std::uint32_t pool_memory_addr = 0x48605cu;
inline constexpr std::uint32_t allocator_ptr_addr = 0x486070u;
inline constexpr std::uint32_t descriptor_offset = 0x105410u;
inline constexpr std::uint32_t raw_capacity = 0x452e8u;
inline constexpr std::uint32_t allocator_vtable = 0x46393cu;

enum class Access : unsigned {
    buffer_base_read,
    init_flag_write,
    pool_memory_read,
    desc_ref_write,
    desc_lock_a_write,
    desc_lock_b_write,
    desc_lock_c_write,
    desc_owner_write,
    desc_used_write,
    desc_base_write,
    desc_size_write,
    desc_vtable_write,
    alloc_ptr_write,
    alloc_null_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        auto buf = mem.template read<4>(Access::buffer_base_read, buffer_base_addr);
        const bool unaligned = mem.test_low_nibble_and_init_size(buf);
        mem.template write<1>(Access::init_flag_write, initialized_flag_addr, 1u);
        std::uint32_t cap = raw_capacity;
        if (unaligned) {
            mem.mark_unaligned();
            mem.align_buffer_16(buf, cap);
        } else {
            mem.mark_aligned();
        }
        const auto pool = mem.template read<4>(Access::pool_memory_read, pool_memory_addr);
        const auto desc = mem.push_esi_compute_descriptor(pool);
        if (desc == 0u) {
            mem.mark_desc_null();
            mem.template write<4>(Access::alloc_null_write, allocator_ptr_addr, 0u);
            mem.return_null();
            return;
        }
        mem.mark_desc_written();
        mem.template write<4>(Access::desc_ref_write, desc + 4u, 1u);
        mem.template write<4>(Access::desc_lock_a_write, desc + 8u, 0u);
        mem.template write<4>(Access::desc_lock_b_write, desc + 0xcu, 0u);
        mem.template write<4>(Access::desc_lock_c_write, desc + 0x10u, 0u);
        mem.template write<4>(Access::desc_owner_write, desc + 0x14u, 0xffffffffu);
        const auto masked_cap = mem.mask_capacity(cap);
        mem.template write<4>(Access::desc_used_write, desc + 0x20u, 0u);
        mem.template write<4>(Access::desc_base_write, desc + 0x18u, buf);
        mem.template write<4>(Access::desc_size_write, desc + 0x1cu, masked_cap);
        mem.template write<4>(Access::desc_vtable_write, desc + 0u, allocator_vtable);
        mem.template write<4>(Access::alloc_ptr_write, allocator_ptr_addr, desc);
        mem.return_written();
    }
};

} // namespace halo2::native_final_startup_init_pool_allocator
