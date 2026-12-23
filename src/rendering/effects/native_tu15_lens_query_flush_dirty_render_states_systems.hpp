#pragma once
// Pure native domain logic for D3D dirty render-state bitmask flush (40B080).
#include <cstddef>
#include <cstdint>

namespace halo2::native_lens_query_flush_dirty_render_states {

inline constexpr std::uint32_t kDirtyFlagsGlobalAddr = 0x411570u;
inline constexpr std::uint32_t kD3dDeviceGlobalPtrAddr = 0x411568u;
inline constexpr std::uint32_t kRetainedDirtyMask = 0xc0000070u;

inline constexpr std::uint32_t kFlushShaderTarget = 0x409a00u;
inline constexpr std::uint32_t kFlushLightsTarget = 0x40d4e0u;
inline constexpr std::uint32_t kFlushVertexStateTarget = 0x409b60u;
inline constexpr std::uint32_t kFlushTexturesTarget = 0x409ee0u;
inline constexpr std::uint32_t kFlushViewportTarget = 0x40a0e0u;
inline constexpr std::uint32_t kFlushTransformTarget = 0x40a2d0u;
inline constexpr std::uint32_t kFlushCombinerTarget = 0x40ab00u;
inline constexpr std::uint32_t kFlushFogTarget = 0x40ae70u;

struct D3dDirtyStateGlobals {
    std::uint32_t device_ptr;
    std::uint32_t pad_04;
    std::uint32_t dirty_flags;
};
static_assert(offsetof(D3dDirtyStateGlobals, dirty_flags) == 8u);

namespace lens_query_flush_dirty_render_states {

enum class Access : unsigned {
    dirty_flags_r,
    device_ptr_r,
    dirty_flags_w,
};

enum class Outcome : unsigned {
    no_dirty_flushes,
    partial_flushes,
    all_eight_flushes,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.push_ebx();
    std::uint32_t dirty = memory.load32(Access::dirty_flags_r, kDirtyFlagsGlobalAddr);
    const bool do_shader = adapter.test_hi_byte_and_push_esi(dirty, 0x01u);
    const std::uint32_t dev = memory.load32(Access::device_ptr_r, kD3dDeviceGlobalPtrAddr);
    unsigned count = 0u;
    if (do_shader) { adapter.call_shader(); ++count; }
    if (adapter.test_hi_byte(dirty, 0x08u)) { dirty = adapter.call_lights(dirty, dev); ++count; }
    if (adapter.test_hi_byte(dirty, 0x40u)) { adapter.call_vertex_state(dev); ++count; }
    if (adapter.test_lo_byte(dirty, 0x0fu)) { adapter.call_textures(dirty, dev); ++count; }
    if (adapter.test_hi_byte(dirty, 0x20u)) { adapter.call_viewport(dev); ++count; }
    if (adapter.test_hi_byte(dirty, 0x04u)) { adapter.call_transform(dev); ++count; }
    if (adapter.test_u32_mask(dirty, 0xff1000u)) { adapter.call_combiner(dirty, dev); ++count; }
    if (adapter.test_hi_byte(dirty, 0x02u)) { adapter.call_fog(dirty, dev); ++count; }
    const std::uint32_t kept = adapter.mask_retained_and_pop_esi(dirty);
    memory.store32(Access::dirty_flags_w, kDirtyFlagsGlobalAddr, kept);
    adapter.finish();
    if (count == 0u) return Outcome::no_dirty_flushes;
    if (count == 8u) return Outcome::all_eight_flushes;
    return Outcome::partial_flushes;
}

} // namespace lens_query_flush_dirty_render_states
} // namespace halo2::native_lens_query_flush_dirty_render_states
