#pragma once
// Native TU1.5 render object effect datum tables allocator (176C80).
// Allocates and initializes 4 effect datum tables via allocator vtable
// *(0x51DF2C) + 16E450 (setting word flag 0x4 at +0x2A), storing pointers to
// 0x51DF74, 0x52D714, 0x52D718, and 0x52D71C.
#include <cstddef>
#include <cstdint>

namespace halo2::native_render_object_alloc_effect_tables {

struct DatumHeaderLayout {
    std::uint8_t pad0[0x2a];
    std::uint16_t flags;
};
static_assert(offsetof(DatumHeaderLayout, flags) == 0x2au);

inline constexpr std::uint32_t kAllocatorPtrGlobal = 0x51df2cu;

struct render_object_alloc_effect_tables {
    enum class Access : unsigned {
        a0_alloc_r, a0_vtbl_r, a0_fn_r, a0_fl_r, a0_fl_w,
        a1_alloc_r, a1_vtbl_r, p0_w, a1_fn_r, a1_fl_r, a1_fl_w,
        a2_alloc_r, a2_vtbl_r, p1_w, a2_fn_r, a2_fl_r, a2_fl_w,
        a3_alloc_r, a3_vtbl_r, p2_w, a3_fn_r, a3_fl_r, a3_fl_w,
        p3_w,
    };

    enum class Outcome : unsigned {
        all_allocated,
        some_or_all_null,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        Outcome outcome = Outcome::all_allocated;

        // Table 0: 0x2a5c -> 0x51df74
        const std::uint32_t al0 = memory.load32(a0_alloc_r, kAllocatorPtrGlobal);
        const std::uint32_t vt0 = memory.load32(a0_vtbl_r, al0);
        port.prolog_push0(al0);
        const std::uint32_t fn0 = memory.load32(a0_fn_r, vt0);
        const std::uint32_t t0 = port.call_alloc0(fn0);
        if (port.check_nonnull_set_ebp4(t0)) {
            port.call_init0(t0);
            const std::uint16_t f = std::uint16_t(memory.load16(a0_fl_r, t0 + 0x2au));
            memory.store16(a0_fl_w, t0 + 0x2au, port.or_flag4_w(f));
        } else {
            outcome = Outcome::some_or_all_null;
        }

        // Table 1: 0x100cc -> 0x52d714
        const std::uint32_t al1 = memory.load32(a1_alloc_r, kAllocatorPtrGlobal);
        const std::uint32_t vt1 = memory.load32(a1_vtbl_r, al1);
        port.push_size(0x176cc4u, 0x100ccu);
        memory.store32(p0_w, 0x51df74u, t0);
        port.set_edi(al1);
        const std::uint32_t fn1 = memory.load32(a1_fn_r, vt1);
        const std::uint32_t t1 = port.call_alloc_n(0x176cd1u, 0x176cd3u, fn1);
        if (port.check_nonnull(t1)) {
            port.call_init_n(t1, 0x176cd9u, 0x176cdau, 0x4662c8u, 0x176cdfu, 0x40u, 0x400u, 0x176cecu, 0x176cf1u);
            const std::uint16_t f = std::uint16_t(memory.load16(a1_fl_r, t1 + 0x2au));
            memory.store16(a1_fl_w, t1 + 0x2au, port.or_flag4_w(f));
        } else {
            outcome = Outcome::some_or_all_null;
        }

        // Table 2: 0x4c6c -> 0x52d718
        const std::uint32_t al2 = memory.load32(a2_alloc_r, kAllocatorPtrGlobal);
        const std::uint32_t vt2 = memory.load32(a2_vtbl_r, al2);
        port.push_size(0x176cfdu, 0x4c6cu);
        memory.store32(p1_w, 0x52d714u, t1);
        port.set_edi(al2);
        const std::uint32_t fn2 = memory.load32(a2_fn_r, vt2);
        const std::uint32_t t2 = port.call_alloc_n(0x176d0au, 0x176d0cu, fn2);
        if (port.check_nonnull(t2)) {
            port.call_init_n(t2, 0x176d12u, 0x176d13u, 0x4662d4u, 0x176d18u, 0x4cu, 0x100u, 0x176d25u, 0x176d2au);
            const std::uint16_t f = std::uint16_t(memory.load16(a2_fl_r, t2 + 0x2au));
            memory.store16(a2_fl_w, t2 + 0x2au, port.or_flag4_w(f));
        } else {
            outcome = Outcome::some_or_all_null;
        }

        // Table 3: 0x346c -> 0x52d71c
        const std::uint32_t al3 = memory.load32(a3_alloc_r, kAllocatorPtrGlobal);
        const std::uint32_t vt3 = memory.load32(a3_vtbl_r, al3);
        port.push_size(0x176d36u, 0x346cu);
        memory.store32(p2_w, 0x52d718u, t2);
        port.set_edi(al3);
        const std::uint32_t fn3 = memory.load32(a3_fn_r, vt3);
        const std::uint32_t t3 = port.call_alloc_n(0x176d43u, 0x176d45u, fn3);
        if (port.check_nonnull(t3)) {
            port.call_init_n(t3, 0x176d4bu, 0x176d4cu, 0x4662e8u, 0x176d51u, 0x34u, 0x100u, 0x176d5eu, 0x176d63u);
            const std::uint16_t f = std::uint16_t(memory.load16(a3_fl_r, t3 + 0x2au));
            memory.store16(a3_fl_w, t3 + 0x2au, port.or_flag4_w(f));
        } else {
            outcome = Outcome::some_or_all_null;
        }

        port.restore_edi();
        memory.store32(p3_w, 0x52d71cu, t3);
        port.epilog();
        return outcome;
    }
};

} // namespace halo2::native_render_object_alloc_effect_tables
