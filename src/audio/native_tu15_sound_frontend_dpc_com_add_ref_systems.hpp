#pragma once
// Pure native logic for DirectSound COM object AddRef (0x00383DEC).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_com_add_ref {

struct RefCountedObject {
    std::uint32_t vtable;
    std::uint32_t ref_count;
};
static_assert(offsetof(RefCountedObject, ref_count) == 0x4u);

namespace sound_frontend_dpc_com_add_ref {

enum class Access : unsigned {
    arg_obj_r,
    ref_count_rmw_r,
    ref_count_rmw_w,
    ref_count_ret_r,
};

enum class Outcome : unsigned {
    incremented,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t obj = memory.load32(Access::arg_obj_r, control.esp() + 4u);
    const std::uint32_t ref_addr = obj + std::uint32_t(offsetof(RefCountedObject, ref_count));
    const std::uint32_t cur = memory.load32(Access::ref_count_rmw_r, ref_addr);
    const std::uint32_t next = control.increment_ref(cur);
    memory.store32(Access::ref_count_rmw_w, ref_addr, next);
    (void)memory.load32(Access::ref_count_ret_r, ref_addr);
    control.finish();
    return Outcome::incremented;
}

} // namespace sound_frontend_dpc_com_add_ref
} // namespace halo2::native_sound_frontend_dpc_com_add_ref
