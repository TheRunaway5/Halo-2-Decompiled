#pragma once
// Pure native logic for HS thread & global tables initialization (0x002112B0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_init_hs_runtime_tables {

inline constexpr std::uint32_t kGameAllocatorPtrAddr = 0x51df2cu;
inline constexpr std::uint32_t kThreadsTablePtrAddr = 0x505e5cu;
inline constexpr std::uint32_t kGlobalsTablePtrAddr = 0x505e58u;
inline constexpr std::uint32_t kThreadsAllocBytes = 0x51e74u;
inline constexpr std::uint32_t kThreadsNameAddr = 0x46221cu;
inline constexpr std::uint32_t kThreadsElementSize = 0x418u;
inline constexpr std::uint32_t kThreadsCapacity = 0x140u;
inline constexpr std::uint32_t kGlobalsAllocBytes = 0x61ccu;
inline constexpr std::uint32_t kGlobalsNameAddr = 0x462210u;
inline constexpr std::uint32_t kGlobalsElementSize = 0x8u;
inline constexpr std::uint32_t kGlobalsCapacity = 0xc00u;
inline constexpr std::uint32_t kPreclaimGlobalCount = 0x41du;
inline constexpr std::uint32_t kInitDatumArrayTarget = 0x16e450u;
inline constexpr std::uint32_t kClearDatumArrayTarget = 0x16e600u;
inline constexpr std::uint32_t kClaimDatumTarget = 0x16e7f0u;
inline constexpr std::uint32_t kInitTypeParserTableTarget = 0x212470u;
inline constexpr std::uint8_t kDynamicFlagBit = 0x4u;

struct HsDatumArrayHeader {
    std::uint8_t prefix[0x29];
    std::uint8_t valid_flag;
    std::uint8_t flags;
};
static_assert(offsetof(HsDatumArrayHeader, valid_flag) == 0x29u);
static_assert(offsetof(HsDatumArrayHeader, flags) == 0x2au);

namespace ui_script_startup_init_hs_runtime_tables {

enum class Access : unsigned {
    alloc1_ptr_r,
    alloc1_vtable_r,
    alloc1_fn_r,
    threads_flags_r,
    threads_flags_w,
    alloc2_ptr_r,
    alloc2_vtable_r,
    threads_ptr_w,
    alloc2_fn_r,
    globals_flags_r,
    globals_flags_w,
    threads_ptr_check_r,
    globals_ptr_w,
    globals_valid_w,
    globals_ptr_loop_r,
};

enum class Outcome : unsigned {
    both_null,
    threads_only,
    globals_only,
    both_populated,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t alloc1 = memory.load32(Access::alloc1_ptr_r, kGameAllocatorPtrAddr);
    const std::uint32_t vt1 = memory.load32(Access::alloc1_vtable_r, alloc1);
    control.enter_and_push_threads_alloc(alloc1);
    const std::uint32_t fn1 = memory.load32(Access::alloc1_fn_r, vt1);
    const std::uint32_t threads = control.call_alloc_threads(fn1);
    const bool has_threads = control.test_threads_nonnull(threads);
    if (has_threads) {
        control.call_init_threads(threads, alloc1);
        const std::uint32_t faddr = threads + std::uint32_t(offsetof(HsDatumArrayHeader, flags));
        memory.store8(Access::threads_flags_w, faddr, control.or_dynamic_flag(memory.load8(Access::threads_flags_r, faddr)));
    }
    const std::uint32_t alloc2 = memory.load32(Access::alloc2_ptr_r, kGameAllocatorPtrAddr);
    const std::uint32_t vt2 = memory.load32(Access::alloc2_vtable_r, alloc2);
    control.push_globals_alloc();
    memory.store32(Access::threads_ptr_w, kThreadsTablePtrAddr, threads);
    control.set_edi(alloc2);
    const std::uint32_t fn2 = memory.load32(Access::alloc2_fn_r, vt2);
    const std::uint32_t globals = control.call_alloc_globals(fn2);
    const bool has_globals = control.test_globals_nonnull(globals);
    if (has_globals) {
        control.call_init_globals(globals, alloc2);
        const std::uint32_t faddr = globals + std::uint32_t(offsetof(HsDatumArrayHeader, flags));
        memory.store8(Access::globals_flags_w, faddr, control.or_dynamic_flag(memory.load8(Access::globals_flags_r, faddr)));
    }
    const std::uint32_t stored_threads = memory.load32(Access::threads_ptr_check_r, kThreadsTablePtrAddr);
    const bool threads_ok = control.test_stored_threads(stored_threads);
    memory.store32(Access::globals_ptr_w, kGlobalsTablePtrAddr, globals);
    if (threads_ok && control.test_globals_after_store(globals)) {
        memory.store8(Access::globals_valid_w, globals + std::uint32_t(offsetof(HsDatumArrayHeader, valid_flag)), 1u);
        control.call_clear_globals();
        (void)memory.load32(Access::globals_ptr_loop_r, kGlobalsTablePtrAddr);
        control.begin_preclaim_loop();
        do {
            control.call_claim_global();
        } while (control.advance_preclaim_and_continue());
    }
    control.tail_call_init_type_parsers();
    if (has_threads && has_globals) return Outcome::both_populated;
    if (has_threads) return Outcome::threads_only;
    if (has_globals) return Outcome::globals_only;
    return Outcome::both_null;
}

} // namespace ui_script_startup_init_hs_runtime_tables
} // namespace halo2::native_ui_script_startup_init_hs_runtime_tables
