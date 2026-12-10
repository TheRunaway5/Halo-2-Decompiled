#pragma once
// Native TU1.5 render object subsystem state initializer (2B480).
// Initializes global render state (including double constant at 0x46A0F0 -> 0x4C6860),
// sentinel handles at 0x4C6874..0x4C6890, calls 3B890/3D260/16780, and allocates
// 0x18 bytes from the scratch heap (0x4F2954/0x4F2950 -> 0x515F0C).
#include <cstdint>

namespace halo2::native_render_object_init_state {

inline constexpr std::uint32_t kDefaultDoubleConst = 0x46a0f0u;
inline constexpr std::uint32_t kHeapOffsetGlobal = 0x4f2954u;
inline constexpr std::uint32_t kHeapBaseGlobal = 0x4f2950u;
inline constexpr std::uint32_t kHeapTagGlobal = 0x4f295cu;
inline constexpr std::uint32_t kRenderStatePtrGlobal = 0x515f0cu;

struct render_object_init_state {
    enum class Access : unsigned {
        g4c6854_w, g4c6858_w, g4c685c_w,
        g4c6874_w, g4c6884_w, g4c6878_w, g4c6888_w,
        g4c687c_w, g4c688c_w, g4c6880_w, g4c6890_w,
        heap_off_read, heap_base_read, heap_off_write,
        alloc_size_write, state_ptr_write,
    };

    enum class Outcome : unsigned {
        initialized,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        port.prolog_and_load_double();
        memory.store32(g4c6854_w, 0x4c6854u, 0u);
        port.spill_double();
        memory.store32(g4c6858_w, 0x4c6858u, 0u);
        memory.store32(g4c685c_w, 0x4c685cu, 0u);
        port.set_neg1_regs();
        memory.store32(g4c6874_w, 0x4c6874u, 0xffffffffu);
        memory.store32(g4c6884_w, 0x4c6884u, 0xffffffffu);
        memory.store32(g4c6878_w, 0x4c6878u, 0xffffffffu);
        memory.store32(g4c6888_w, 0x4c6888u, 0xffffffffu);
        port.save_esi();
        memory.store32(g4c687c_w, 0x4c687cu, 0xffffffffu);
        memory.store32(g4c688c_w, 0x4c688cu, 0xffffffffu);
        port.save_edi();
        memory.store32(g4c6880_w, 0x4c6880u, 0xffffffffu);
        memory.store32(g4c6890_w, 0x4c6890u, 0xffffffffu);
        port.call_sub_inits();

        const std::uint32_t off = memory.load32(heap_off_read, kHeapOffsetGlobal);
        const std::uint32_t base = memory.load32(heap_base_read, kHeapBaseGlobal);
        const std::uint32_t ptr = port.bump_heap(off, base, 0x18u);
        memory.store32(heap_off_write, kHeapOffsetGlobal, off + 0x18u);
        port.prepare_register_alloc();
        memory.store32(alloc_size_write, port.esp() + 0xcu, 0x18u);
        port.call_register_alloc();
        memory.store32(state_ptr_write, kRenderStatePtrGlobal, ptr);
        port.epilog();
        return Outcome::initialized;
    }
};

} // namespace halo2::native_render_object_init_state
