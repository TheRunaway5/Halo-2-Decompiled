#pragma once
// Native TU1.5 render lights globals allocator (171E10).
// Allocates 0x14 bytes from the scratch heap (0x4F2954/0x4F2950), registers via
// 166A80, and stores the resulting pointer into 0x51DF70.
#include <cstdint>

namespace halo2::native_render_object_init_lights_globals {

inline constexpr std::uint32_t kHeapOffsetGlobal = 0x4f2954u;
inline constexpr std::uint32_t kHeapBaseGlobal = 0x4f2950u;
inline constexpr std::uint32_t kHeapTagGlobal = 0x4f295cu;
inline constexpr std::uint32_t kLightsGlobalsPtr = 0x51df70u;

struct render_object_init_lights_globals {
    enum class Access : unsigned {
        heap_off_read, heap_base_read, heap_off_write, alloc_size_write, ptr_write,
    };

    enum class Outcome : unsigned {
        initialized,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        port.prolog();
        const std::uint32_t off = memory.load32(heap_off_read, kHeapOffsetGlobal);
        const std::uint32_t base = memory.load32(heap_base_read, kHeapBaseGlobal);
        const std::uint32_t ptr = port.bump_heap(off, base);
        memory.store32(heap_off_write, kHeapOffsetGlobal, off + 0x14u);
        port.prepare_register();
        memory.store32(alloc_size_write, port.esp() + 0xcu, 0x14u);
        port.call_register();
        memory.store32(ptr_write, kLightsGlobalsPtr, ptr);
        port.epilog();
        return Outcome::initialized;
    }
};

} // namespace halo2::native_render_object_init_lights_globals
