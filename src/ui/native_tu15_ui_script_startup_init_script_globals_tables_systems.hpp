#pragma once
// Pure native logic for HS script globals datum tables setup (0x001E6FB0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_init_script_globals_tables {

inline constexpr std::uint32_t kGameAllocatorPtrAddr = 0x51df2cu;
inline constexpr std::uint32_t kGlobalsTablePtrAddr = 0x5020b0u;
inline constexpr std::uint32_t kSecondaryTablePtrAddr = 0x5020acu;
inline constexpr std::uint32_t kGlobalsAllocBytes = 0x294u;
inline constexpr std::uint32_t kGlobalsNameAddr = 0x461afcu;
inline constexpr std::uint32_t kSecondaryNameAddr = 0x461af0u;
inline constexpr std::uint32_t kGlobalsElementSize = 0xcu;
inline constexpr std::uint32_t kGlobalsCapacity = 0x30u;
inline constexpr std::uint32_t kSecondaryCapacity = 0x80u;
inline constexpr std::uint32_t kInitDatumArrayTarget = 0x16e450u;
inline constexpr std::uint32_t kCreateNamedDatumArrayTarget = 0x29ff80u;
inline constexpr std::uint8_t kDynamicFlagBit = 0x4u;

struct ScriptGlobalsDatumHeader {
    std::uint8_t prefix[0x2a];
    std::uint8_t flags;
};
static_assert(offsetof(ScriptGlobalsDatumHeader, flags) == 0x2au);

namespace ui_script_startup_init_script_globals_tables {

enum class Access : unsigned {
    allocator_ptr_r,
    allocator_vtable_r,
    alloc_fn_r,
    header_flags_r,
    header_flags_w,
    globals_table_ptr_w,
    secondary_table_ptr_w,
};

enum class Outcome : unsigned {
    alloc_failed,
    allocated_both,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t allocator = memory.load32(Access::allocator_ptr_r, kGameAllocatorPtrAddr);
    const std::uint32_t vtable = memory.load32(Access::allocator_vtable_r, allocator);
    control.enter_and_push_alloc(allocator);
    const std::uint32_t alloc_fn = memory.load32(Access::alloc_fn_r, vtable);
    const std::uint32_t table = control.call_allocator(alloc_fn);
    const bool ok = control.is_nonnull(table);
    if (ok) {
        control.call_init_datum_array(table, allocator);
        const std::uint32_t flags_addr = table + std::uint32_t(offsetof(ScriptGlobalsDatumHeader, flags));
        const std::uint32_t old_flags = memory.load8(Access::header_flags_r, flags_addr);
        memory.store8(Access::header_flags_w, flags_addr, control.or_dynamic_flag(old_flags));
    }
    control.prepare_secondary_table();
    memory.store32(Access::globals_table_ptr_w, kGlobalsTablePtrAddr, table);
    const std::uint32_t secondary = control.call_create_secondary();
    memory.store32(Access::secondary_table_ptr_w, kSecondaryTablePtrAddr, secondary);
    control.finish();
    return ok ? Outcome::allocated_both : Outcome::alloc_failed;
}

} // namespace ui_script_startup_init_script_globals_tables
} // namespace halo2::native_ui_script_startup_init_script_globals_tables
