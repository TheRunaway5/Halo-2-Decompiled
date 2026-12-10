#pragma once
// Native TU1.5 render object frame globals initializer (186CB0).
// Allocates 0x4204 bytes from the scratch heap (-> 0x4F9B50 via 166A80),
// zeroes 0x4F722C, and fills 8 handle sentinels at 0x4F9330..0x4F934C with -1.
#include <cstdint>

namespace halo2::native_render_object_init_frame_globals {

inline constexpr std::uint32_t kHeapOffsetGlobal = 0x4f2954u;
inline constexpr std::uint32_t kHeapBaseGlobal = 0x4f2950u;
inline constexpr std::uint32_t kHeapTagGlobal = 0x4f295cu;
inline constexpr std::uint32_t kFrameGlobalsPtr = 0x4f9b50u;
inline constexpr std::uint32_t kFrameCountGlobal = 0x4f722cu;

struct render_object_init_frame_globals {
    enum class Access : unsigned {
        heap_off_r, heap_base_r, heap_off_w, alloc_size_w,
        ptr_w, zero_w,
        s0_w, s1_w, s2_w, s3_w, s4_w, s5_w, s6_w, s7_w,
    };

    enum class Outcome : unsigned {
        initialized,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        port.prolog();
        const std::uint32_t off = memory.load32(heap_off_r, kHeapOffsetGlobal);
        const std::uint32_t base = memory.load32(heap_base_r, kHeapBaseGlobal);
        const std::uint32_t ptr = port.bump_heap(off, base);
        memory.store32(heap_off_w, kHeapOffsetGlobal, off + 0x4204u);
        port.prepare_register();
        memory.store32(alloc_size_w, port.esp() + 0xcu, 0x4204u);
        port.call_register_and_set_neg1();
        memory.store32(ptr_w, kFrameGlobalsPtr, ptr);
        memory.store32(zero_w, kFrameCountGlobal, 0u);
        memory.store32(s0_w, 0x4f9330u, 0xffffffffu);
        memory.store32(s1_w, 0x4f9334u, 0xffffffffu);
        memory.store32(s2_w, 0x4f9338u, 0xffffffffu);
        memory.store32(s3_w, 0x4f933cu, 0xffffffffu);
        memory.store32(s4_w, 0x4f9340u, 0xffffffffu);
        memory.store32(s5_w, 0x4f9344u, 0xffffffffu);
        memory.store32(s6_w, 0x4f9348u, 0xffffffffu);
        memory.store32(s7_w, 0x4f934cu, 0xffffffffu);
        port.epilog();
        return Outcome::initialized;
    }
};

} // namespace halo2::native_render_object_init_frame_globals
