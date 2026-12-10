#pragma once
// Pure native logic for DirectSound singleton creation or AddRef (0x0038780A).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_create_singleton {

inline constexpr std::uint32_t kSingletonGlobalAddr = 0x391278u;
inline constexpr std::uint32_t kAddRefNullableTarget = 0x38524fu;
inline constexpr std::uint32_t kAllocObjectTarget = 0x383d5fu;
inline constexpr std::uint32_t kConstructDsTarget = 0x384212u;
inline constexpr std::uint32_t kInitCoreTarget = 0x3876d1u;

struct ComReleaseVtable {
    std::uint32_t query_interface;
    std::uint32_t add_ref;
    std::uint32_t release;
};
static_assert(offsetof(ComReleaseVtable, release) == 0x8u);

namespace sound_sdk_create_singleton {

enum class Access : unsigned {
    singleton_r,
    arg_out_existing_r,
    out_existing_w,
    arg_out_created_r,
    out_created_w,
    vtable_release_r,
    release_fn_r,
};

enum class Outcome : unsigned {
    reused_existing,
    oom_alloc,
    created_new,
    init_failed_released,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t existing = memory.load32(Access::singleton_r, kSingletonGlobalAddr);
    control.prolog();
    if (!control.test_zero32(existing)) {
        const std::uint32_t added = control.call_add_ref(existing);
        const std::uint32_t out = memory.load32(Access::arg_out_existing_r, control.esp() + 8u);
        memory.store32(Access::out_existing_w, out, added);
        control.finish();
        return Outcome::reused_existing;
    }

    const std::uint32_t raw = control.push_edi_and_alloc();
    const std::uint32_t obj = control.construct_if_allocated(raw);
    if (!control.ptr_to_hresult_failed(obj)) {
        if (!control.init_core_failed(obj)) {
            const std::uint32_t out = memory.load32(Access::arg_out_created_r, control.esp() + 0xcu);
            memory.store32(Access::out_created_w, out, obj);
            control.pop_edi_and_finish();
            return Outcome::created_new;
        }
    }

    if (!control.test_zero32(obj)) {
        const std::uint32_t vtbl = memory.load32(Access::vtable_release_r, obj);
        control.push_release_this(obj);
        const std::uint32_t rel_fn = memory.load32(Access::release_fn_r, vtbl + std::uint32_t(offsetof(ComReleaseVtable, release)));
        control.call_release(rel_fn);
        control.pop_edi_and_finish();
        return Outcome::init_failed_released;
    }
    control.pop_edi_and_finish();
    return Outcome::oom_alloc;
}

} // namespace sound_sdk_create_singleton
} // namespace halo2::native_sound_sdk_create_singleton
