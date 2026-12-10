#pragma once
// Native TU1.5 render object cluster datum table allocator (3D260).
// Allocates 0x1006C bytes via global allocator vtable *(0x51DF2C), initializes
// the datum table (16E450) and sets bit 0x4 at +0x2A if non-null, storing the
// pointer to 0x515F14 and sentinel -1 to 0x4CE3F0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_render_object_alloc_cluster_table {

struct DatumHeaderLayout {
    std::uint8_t pad0[0x2a];
    std::uint8_t flags;
};
static_assert(offsetof(DatumHeaderLayout, flags) == 0x2au);

inline constexpr std::uint32_t kAllocatorPtrGlobal = 0x51df2cu;
inline constexpr std::uint32_t kTableNameString = 0x45c5e0u;
inline constexpr std::uint32_t kClusterTablePtrGlobal = 0x515f14u;
inline constexpr std::uint32_t kClusterIndexGlobal = 0x4ce3f0u;

struct render_object_alloc_cluster_table {
    enum class Access : unsigned {
        allocator_ptr_read,
        allocator_vtable_read,
        allocator_fn_read,
        datum_flags_read,
        datum_flags_write,
        table_ptr_write,
        sentinel_write,
    };

    enum class Outcome : unsigned {
        alloc_failed_null,
        allocated_and_initialized,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t alloc = memory.load32(allocator_ptr_read, kAllocatorPtrGlobal);
        const std::uint32_t vtable = memory.load32(allocator_vtable_read, alloc);
        port.push_alloc_args(alloc);
        const std::uint32_t fn = memory.load32(allocator_fn_read, vtable);
        const std::uint32_t table = port.call_alloc_vtable(fn);
        Outcome outcome = Outcome::alloc_failed_null;
        if (port.check_nonnull(table)) {
            outcome = Outcome::allocated_and_initialized;
            port.call_init_datum(table);
            const std::uint8_t f = std::uint8_t(memory.load8(datum_flags_read, table + offsetof(DatumHeaderLayout, flags)));
            const std::uint8_t nf = port.or_flag4(f);
            memory.store8(datum_flags_write, table + offsetof(DatumHeaderLayout, flags), nf);
            port.restore_ebx();
        }
        port.restore_edi();
        memory.store32(table_ptr_write, kClusterTablePtrGlobal, table);
        memory.store32(sentinel_write, kClusterIndexGlobal, 0xffffffffu);
        port.epilog();
        return outcome;
    }
};

} // namespace halo2::native_render_object_alloc_cluster_table
