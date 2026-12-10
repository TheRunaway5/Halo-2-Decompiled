#pragma once
// Native TU1.5 render object pool allocator (3B890).
// Allocates 3 virtual memory pools (0xF000, 0x6000, 0x3000) via 33B3AC,
// invoking error handler 2DBC2E on null return, and initializes pool header
// capacities/counts/pointers at 0x4CE268..0x4CE2AC.
#include <cstdint>

namespace halo2::native_render_object_alloc_pools {

inline constexpr std::uint32_t kVirtualAllocTarget = 0x33b3acu;
inline constexpr std::uint32_t kOutOfMemoryTarget = 0x2dbc2eu;

struct render_object_alloc_pools {
    enum class Access : unsigned {
        p0_cap_w, p0_cnt_w,
        p0_ptr_w, p1_cap_w, p1_cnt_w,
        p1_ptr_w, p2_cap_w, p2_cnt_w,
        p2_ptr_w,
    };

    enum class Outcome : unsigned {
        all_succeeded,
        had_null_fallback,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        Outcome outcome = Outcome::all_succeeded;
        port.prolog_push_pool0();
        memory.store32(p0_cap_w, 0x4ce268u, 0xa00u);
        memory.store32(p0_cnt_w, 0x4ce26cu, 0u);
        const std::uint32_t p0 = port.call_alloc(0x3b8b3u, 0x3b8b8u);
        if (!port.check_nonnull(p0)) {
            outcome = Outcome::had_null_fallback;
            port.call_oom(0x3b8beu, 0x3b8c3u);
        }
        port.push_pool1();
        memory.store32(p0_ptr_w, 0x4ce27cu, p0);
        memory.store32(p1_cap_w, 0x4ce280u, 0x400u);
        memory.store32(p1_cnt_w, 0x4ce284u, 0u);
        const std::uint32_t p1 = port.call_alloc(0x3b8ebu, 0x3b8f0u);
        if (!port.check_nonnull(p1)) {
            outcome = Outcome::had_null_fallback;
            port.call_oom(0x3b8f6u, 0x3b8fbu);
        }
        port.push_pool2();
        memory.store32(p1_ptr_w, 0x4ce294u, p1);
        memory.store32(p2_cap_w, 0x4ce298u, 0x200u);
        memory.store32(p2_cnt_w, 0x4ce29cu, 0u);
        const std::uint32_t p2 = port.call_alloc(0x3b923u, 0x3b928u);
        if (!port.check_nonnull(p2)) {
            outcome = Outcome::had_null_fallback;
            port.call_oom(0x3b92eu, 0x3b933u);
        }
        memory.store32(p2_ptr_w, 0x4ce2acu, p2);
        port.epilog();
        return outcome;
    }
};

} // namespace halo2::native_render_object_alloc_pools
