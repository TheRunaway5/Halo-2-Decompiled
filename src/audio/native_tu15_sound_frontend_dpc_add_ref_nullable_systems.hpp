#pragma once
// Pure native logic for DirectSound nullable COM AddRef helper (0x0038524F).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_add_ref_nullable {

struct ComVtable {
    std::uint32_t query_interface;
    std::uint32_t add_ref;
};
static_assert(offsetof(ComVtable, add_ref) == 0x4u);

struct ComObject {
    std::uint32_t vtable_ptr;
};
static_assert(offsetof(ComObject, vtable_ptr) == 0x0u);

namespace sound_frontend_dpc_add_ref_nullable {

enum class Access : unsigned {
    arg_obj_r,
    vtable_r,
    add_ref_fn_r,
};

enum class Outcome : unsigned {
    null_object,
    added_ref,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.save_esi();
    const std::uint32_t obj = memory.load32(Access::arg_obj_r, control.esp() + 8u);
    if (control.test_null(obj)) {
        control.finish(obj);
        return Outcome::null_object;
    }
    const std::uint32_t vtable = memory.load32(Access::vtable_r, obj + std::uint32_t(offsetof(ComObject, vtable_ptr)));
    control.push_this(obj);
    const std::uint32_t add_ref_fn = memory.load32(Access::add_ref_fn_r, vtable + std::uint32_t(offsetof(ComVtable, add_ref)));
    control.call_add_ref(add_ref_fn);
    control.finish(obj);
    return Outcome::added_ref;
}

} // namespace sound_frontend_dpc_add_ref_nullable
} // namespace halo2::native_sound_frontend_dpc_add_ref_nullable
