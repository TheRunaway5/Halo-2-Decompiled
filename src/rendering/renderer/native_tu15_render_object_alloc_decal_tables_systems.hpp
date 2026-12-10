#pragma once
// Native TU1.5 render object decal datum tables allocator (17E640).
// Allocates and initializes 2 decal datum tables (0x486C -> 0x4F7214,
// 0xE0CC -> 0x4F7210), ensuring atomic pair allocation: if exactly one
// table succeeded, clears the other pointer to nullptr.
#include <cstddef>
#include <cstdint>

namespace halo2::native_render_object_alloc_decal_tables {

struct DatumHeaderLayout {
    std::uint8_t pad0[0x2a];
    std::uint8_t flags;
};
static_assert(offsetof(DatumHeaderLayout, flags) == 0x2au);

inline constexpr std::uint32_t kAllocatorPtrGlobal = 0x51df2cu;
inline constexpr std::uint32_t kDecalTable0Global = 0x4f7214u;
inline constexpr std::uint32_t kDecalTable1Global = 0x4f7210u;

struct render_object_alloc_decal_tables {
    enum class Access : unsigned {
        a0_alloc_r, a0_vtbl_r, a0_fn_r, a0_fl_r, a0_fl_w,
        a1_alloc_r, a1_vtbl_r, p0_w, a1_fn_r, a1_fl_r, a1_fl_w,
        p0_reload_r, p1_w, p0_clear_w, p1_clear_w,
    };

    enum class Outcome : unsigned {
        both_allocated,
        both_null,
        cleared_first_on_second_null,
        cleared_second_on_first_null,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t al0 = memory.load32(a0_alloc_r, kAllocatorPtrGlobal);
        const std::uint32_t vt0 = memory.load32(a0_vtbl_r, al0);
        port.prolog_push0(al0);
        const std::uint32_t fn0 = memory.load32(a0_fn_r, vt0);
        const std::uint32_t t0 = port.call_alloc(0x17e652u, 0x17e654u, fn0);
        if (port.check_nonnull(t0)) {
            port.call_init(t0, 0x17e65au, 0x17e65bu, 0x45f89cu, 0x17e660u, 0x48u, 0x100u, 0x17e66du, 0x17e672u);
            const std::uint8_t f = std::uint8_t(memory.load8(a0_fl_r, t0 + 0x2au));
            memory.store8(a0_fl_w, t0 + 0x2au, port.or_flag4(f));
        }

        const std::uint32_t al1 = memory.load32(a1_alloc_r, kAllocatorPtrGlobal);
        const std::uint32_t vt1 = memory.load32(a1_vtbl_r, al1);
        port.push_size(0x17e67eu, 0xe0ccu);
        memory.store32(p0_w, kDecalTable0Global, t0);
        port.set_edi(al1);
        const std::uint32_t fn1 = memory.load32(a1_fn_r, vt1);
        const std::uint32_t t1 = port.call_alloc(0x17e68bu, 0x17e68du, fn1);
        if (port.check_nonnull(t1)) {
            port.call_init(t1, 0x17e693u, 0x17e694u, 0x45f88cu, 0x17e699u, 0x38u, 0x400u, 0x17e6a6u, 0x17e6abu);
            const std::uint8_t f = std::uint8_t(memory.load8(a1_fl_r, t1 + 0x2au));
            memory.store8(a1_fl_w, t1 + 0x2au, port.or_flag4(f));
        }

        const std::uint32_t t0_check = memory.load32(p0_reload_r, kDecalTable0Global);
        const bool first_nonnull = port.cmp_nonnull_zero_eax(t0_check);
        memory.store32(p1_w, kDecalTable1Global, t1);
        if (first_nonnull) {
            if (!port.cmp_second_nonnull(t1)) {
                memory.store32(p0_clear_w, kDecalTable0Global, 0u);
                port.epilog_common();
                return Outcome::cleared_first_on_second_null;
            }
            port.epilog_common();
            return Outcome::both_allocated;
        }
        if (!port.cmp_second_nonnull(t1)) {
            port.epilog_common();
            return Outcome::both_null;
        }
        port.pop_edi_esi_for_clear1();
        memory.store32(p1_clear_w, kDecalTable1Global, 0u);
        port.epilog_after_clear1();
        return Outcome::cleared_second_on_first_null;
    }
};

} // namespace halo2::native_render_object_alloc_decal_tables
