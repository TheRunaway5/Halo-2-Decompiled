#pragma once
// Pure native logic for HS scripting subsystem startup (0x002129D0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_init_hs_scripting_system {

inline constexpr std::uint32_t kScriptAllocatorPtrAddr = 0x474cb8u;
inline constexpr std::uint32_t kSyntaxNodesPtrAddr = 0x505e6cu;
inline constexpr std::uint32_t kSyntaxHeaderAllocBytes = 0x124cu;
inline constexpr std::uint32_t kSyntaxNodesOffset = 0x4cu;
inline constexpr std::uint32_t kSyntaxNodeSize = 0x14u;
inline constexpr std::uint32_t kSyntaxNodeCapacity = 0x9000u;
inline constexpr std::uint32_t kSyntaxNodesNameAddr = 0x462240u;
inline constexpr std::uint32_t kInitExternalDatumArrayTarget = 0x16e4b0u;
inline constexpr std::uint32_t kInitScriptGlobalsTarget = 0x1e6fb0u;
inline constexpr std::uint32_t kInitHsRuntimeTablesTarget = 0x2112b0u;
inline constexpr std::uint32_t kResetHsScriptingTarget = 0x212a20u;

struct HsSyntaxArrayContainer {
    std::uint8_t header[0x4c];
    std::uint8_t inline_storage[4];
};
static_assert(offsetof(HsSyntaxArrayContainer, inline_storage) == kSyntaxNodesOffset);

namespace ui_script_startup_init_hs_scripting_system {

enum class Access : unsigned {
    allocator_ptr_r,
    allocator_vtable_r,
    alloc_fn_r,
    syntax_ptr_w,
};

enum class Outcome : unsigned {
    alloc_failed,
    allocated_and_initialized,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t allocator = memory.load32(Access::allocator_ptr_r, kScriptAllocatorPtrAddr);
    const std::uint32_t vtable = memory.load32(Access::allocator_vtable_r, allocator);
    control.enter_and_push_alloc(allocator);
    const std::uint32_t alloc_fn = memory.load32(Access::alloc_fn_r, vtable);
    const std::uint32_t syntax_array = control.call_allocator(alloc_fn);
    const bool ok = control.is_nonnull(syntax_array);
    if (ok) {
        control.call_init_syntax_array(syntax_array, allocator);
    }
    memory.store32(Access::syntax_ptr_w, kSyntaxNodesPtrAddr, syntax_array);
    control.call_subsystems_and_tail_reset();
    return ok ? Outcome::allocated_and_initialized : Outcome::alloc_failed;
}

} // namespace ui_script_startup_init_hs_scripting_system
} // namespace halo2::native_ui_script_startup_init_hs_scripting_system
