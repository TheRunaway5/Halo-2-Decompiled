#pragma once
// Native TU1.5 render object LRU cache & GPU vertex buffer initializer (43880).
// Allocates a 12-byte D3D resource header (33B3AC), carves 0x14000 bytes from
// the top-down heap (0x4F2958/0x4F2950 + 0x3FE000), masks physical address
// unless resource type == 0x20000, allocates and initializes a 0x613C-byte LRU
// cache (13FC50), and fills 0x400 lookup slots at 0x4D4FB8 with -1.
#include <cstddef>
#include <cstdint>

namespace halo2::native_render_object_alloc_cache_buffers {

struct D3dResourceHeaderLayout {
    std::uint32_t common;
    std::uint32_t data_addr;
    std::uint32_t lock_count;
};
static_assert(offsetof(D3dResourceHeaderLayout, common) == 0x0u);
static_assert(offsetof(D3dResourceHeaderLayout, data_addr) == 0x4u);
static_assert(offsetof(D3dResourceHeaderLayout, lock_count) == 0x8u);

inline constexpr std::uint32_t kHeapTopOffGlobal = 0x4f2958u;
inline constexpr std::uint32_t kHeapBaseGlobal = 0x4f2950u;
inline constexpr std::uint32_t kHeapTagGlobal = 0x4f295cu;
inline constexpr std::uint32_t kResourcePtrGlobal = 0x515f24u;
inline constexpr std::uint32_t kAllocatorPtrGlobal = 0x51df2cu;
inline constexpr std::uint32_t kCacheTableGlobal = 0x4d4fb8u;
inline constexpr std::uint32_t kCachePtrGlobal = 0x515f28u;

struct render_object_alloc_cache_buffers {
    enum class Access : unsigned {
        res_common_init_write,
        heap_top_read,
        heap_base_read,
        heap_top_write,
        res_ptr_write,
        alloc_size_write,
        res_common_read,
        res_data_write1,
        res_lock_write,
        allocator_ptr_read,
        res_data_write2,
        allocator_vtable_read,
        allocator_fn_read,
        cache_table_fill_write,
        cache_ptr_write,
    };

    enum class Outcome : unsigned {
        type_unmasked,
        type_masked_physical,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        port.prolog_and_push_res_alloc();
        std::uint32_t res = port.call_alloc_res();
        if (!port.check_nonnull(res)) {
            res = port.call_oom();
        }
        memory.store32(res_common_init_write, res + offsetof(D3dResourceHeaderLayout, common), 1u);
        const std::uint32_t top = memory.load32(heap_top_read, kHeapTopOffGlobal);
        const std::uint32_t base = memory.load32(heap_base_read, kHeapBaseGlobal);
        std::uint32_t buf_addr = port.compute_top_alloc(top, base);
        memory.store32(heap_top_write, kHeapTopOffGlobal, top + 0x14000u);
        port.prepare_register_alloc();
        memory.store32(res_ptr_write, kResourcePtrGlobal, res);
        memory.store32(alloc_size_write, port.esp() + 0x10u, 0x14000u);
        buf_addr = port.add_heap_offset_and_register(buf_addr);

        const std::uint32_t common = memory.load32(res_common_read, res + offsetof(D3dResourceHeaderLayout, common));
        const bool is_type2 = port.check_type_0x20000(common);
        memory.store32(res_data_write1, res + offsetof(D3dResourceHeaderLayout, data_addr), buf_addr);
        memory.store32(res_lock_write, res + offsetof(D3dResourceHeaderLayout, lock_count), 0u);
        Outcome outcome = Outcome::type_unmasked;
        if (!is_type2) {
            outcome = Outcome::type_masked_physical;
            buf_addr = port.mask_physical_addr(buf_addr);
        }
        const std::uint32_t alloc = memory.load32(allocator_ptr_read, kAllocatorPtrGlobal);
        memory.store32(res_data_write2, res + offsetof(D3dResourceHeaderLayout, data_addr), buf_addr);
        const std::uint32_t vtable = memory.load32(allocator_vtable_read, alloc);
        port.push_cache_alloc(alloc);
        const std::uint32_t fn = memory.load32(allocator_fn_read, vtable);
        const std::uint32_t cache = port.call_alloc_and_init_lru(fn);

        std::uint32_t dst = port.begin_fill_table();
        const std::uint32_t step4 = port.df_set() ? 0xfffffffcu : 4u;
        for (std::uint32_t i = 0u; i < 0x400u; ++i) {
            memory.store32(cache_table_fill_write, dst, 0xffffffffu);
            port.step_stosd(dst, step4);
        }
        port.restore_edi();
        memory.store32(cache_ptr_write, kCachePtrGlobal, cache);
        port.epilog();
        return outcome;
    }
};

} // namespace halo2::native_render_object_alloc_cache_buffers
