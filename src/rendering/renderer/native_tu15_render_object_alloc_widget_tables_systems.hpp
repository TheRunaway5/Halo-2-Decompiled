#pragma once
// Native TU1.5 render object widget/contrail tables allocator (1800B0).
// Allocates a 0x100CC datum table via allocator vtable *(0x51DF2C) + 16E450
// (-> 0x4F7220), allocates 0x3C2C bytes from scratch heap (-> 0x4F721C via
// 166A80), and calls 43880 to allocate cache buffers.
#include <cstdint>

namespace halo2::native_render_object_alloc_widget_tables {

inline constexpr std::uint32_t kAllocatorPtrGlobal = 0x51df2cu;
inline constexpr std::uint32_t kHeapOffsetGlobal = 0x4f2954u;
inline constexpr std::uint32_t kHeapBaseGlobal = 0x4f2950u;
inline constexpr std::uint32_t kHeapTagGlobal = 0x4f295cu;
inline constexpr std::uint32_t kWidgetTablePtrGlobal = 0x4f7220u;
inline constexpr std::uint32_t kWidgetHeapPtrGlobal = 0x4f721cu;

struct render_object_alloc_widget_tables {
    enum class Access : unsigned {
        alloc_ptr_r, vtbl_r, fn_r, fl_r, fl_w,
        heap_off_r, heap_base_r, tbl_ptr_w, heap_off_w, alloc_size_w, heap_ptr_w,
    };

    enum class Outcome : unsigned {
        table_null,
        table_allocated,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        port.prolog_save_ecx();
        const std::uint32_t alloc = memory.load32(alloc_ptr_r, kAllocatorPtrGlobal);
        const std::uint32_t vtbl = memory.load32(vtbl_r, alloc);
        port.push_alloc_args(alloc);
        const std::uint32_t fn = memory.load32(fn_r, vtbl);
        const std::uint32_t tbl = port.call_alloc(fn);
        Outcome outcome = Outcome::table_null;
        if (port.check_nonnull(tbl)) {
            outcome = Outcome::table_allocated;
            port.call_init_datum(tbl);
            const std::uint8_t f = std::uint8_t(memory.load8(fl_r, tbl + 0x2au));
            memory.store8(fl_w, tbl + 0x2au, port.or_flag4(f));
            port.restore_ebx();
        }
        const std::uint32_t off = memory.load32(heap_off_r, kHeapOffsetGlobal);
        const std::uint32_t base = memory.load32(heap_base_r, kHeapBaseGlobal);
        memory.store32(tbl_ptr_w, kWidgetTablePtrGlobal, tbl);
        const std::uint32_t hptr = port.bump_heap(off, base);
        memory.store32(heap_off_w, kHeapOffsetGlobal, off + 0x3c2cu);
        port.prepare_register();
        memory.store32(alloc_size_w, port.esp() + 0xcu, 0x3c2cu);
        port.call_register();
        memory.store32(heap_ptr_w, kWidgetHeapPtrGlobal, hptr);
        port.call_cache_buffers_and_epilog();
        return outcome;
    }
};

} // namespace halo2::native_render_object_alloc_widget_tables
