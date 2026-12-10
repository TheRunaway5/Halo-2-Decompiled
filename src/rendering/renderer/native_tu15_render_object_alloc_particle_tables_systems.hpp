#pragma once
// Native TU1.5 render object particle datum tables allocator (1789F0).
// Allocates and initializes 2 particle datum tables via allocator vtable
// *(0x51DF2C) + 16E450 (0x1906C -> 0x4F720C, 0x788C -> 0x4F7208), then
// tail-calls 176C80 to allocate the effect tables.
#include <cstddef>
#include <cstdint>

namespace halo2::native_render_object_alloc_particle_tables {

struct DatumHeaderLayout {
    std::uint8_t pad0[0x2a];
    std::uint8_t flags;
};
static_assert(offsetof(DatumHeaderLayout, flags) == 0x2au);

inline constexpr std::uint32_t kAllocatorPtrGlobal = 0x51df2cu;

struct render_object_alloc_particle_tables {
    enum class Access : unsigned {
        a0_alloc_r, a0_vtbl_r, a0_fn_r, a0_fl_r, a0_fl_w,
        a1_alloc_r, a1_vtbl_r, p0_w, a1_fn_r, a1_fl_r, a1_fl_w,
        p1_w,
    };

    enum class Outcome : unsigned {
        all_allocated,
        had_null_table,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        Outcome outcome = Outcome::all_allocated;

        const std::uint32_t al0 = memory.load32(a0_alloc_r, kAllocatorPtrGlobal);
        const std::uint32_t vt0 = memory.load32(a0_vtbl_r, al0);
        port.prolog_push0(al0);
        const std::uint32_t fn0 = memory.load32(a0_fn_r, vt0);
        const std::uint32_t t0 = port.call_alloc(0x178a02u, 0x178a04u, fn0);
        if (port.check_nonnull(t0)) {
            port.call_init(t0, 0x178a0au, 0x178a0bu, 0x45f884u, 0x178a10u, 0x190u, 0x100u, 0x178a1du, 0x178a22u);
            const std::uint8_t f = std::uint8_t(memory.load8(a0_fl_r, t0 + 0x2au));
            memory.store8(a0_fl_w, t0 + 0x2au, port.or_flag4(f));
        } else {
            outcome = Outcome::had_null_table;
        }

        const std::uint32_t al1 = memory.load32(a1_alloc_r, kAllocatorPtrGlobal);
        const std::uint32_t vt1 = memory.load32(a1_vtbl_r, al1);
        port.push_size(0x178a2eu, 0x788cu);
        memory.store32(p0_w, 0x4f720cu, t0);
        port.set_edi(al1);
        const std::uint32_t fn1 = memory.load32(a1_fn_r, vt1);
        const std::uint32_t t1 = port.call_alloc(0x178a3bu, 0x178a3du, fn1);
        if (port.check_nonnull(t1)) {
            port.call_init(t1, 0x178a43u, 0x178a44u, 0x45f874u, 0x178a49u, 0x3cu, 0x200u, 0x178a56u, 0x178a5bu);
            const std::uint8_t f = std::uint8_t(memory.load8(a1_fl_r, t1 + 0x2au));
            memory.store8(a1_fl_w, t1 + 0x2au, port.or_flag4(f));
        } else {
            outcome = Outcome::had_null_table;
        }

        port.restore_edi();
        memory.store32(p1_w, 0x4f7208u, t1);
        port.tail_effect_tables();
        return outcome;
    }
};

} // namespace halo2::native_render_object_alloc_particle_tables
