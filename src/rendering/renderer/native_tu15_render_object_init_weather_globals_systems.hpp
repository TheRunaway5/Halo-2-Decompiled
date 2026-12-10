#pragma once
// Native TU1.5 render weather globals allocator & zero-initializer (228260).
// Allocates 0x360 bytes from the scratch heap (0x4F2954/0x4F2950), registers via
// 166A80, zeroes 0xD8 dwords (rep stosd), and stores pointer to 0x50EBF0.
#include <cstdint>

namespace halo2::native_render_object_init_weather_globals {

inline constexpr std::uint32_t kHeapOffsetGlobal = 0x4f2954u;
inline constexpr std::uint32_t kHeapBaseGlobal = 0x4f2950u;
inline constexpr std::uint32_t kHeapTagGlobal = 0x4f295cu;
inline constexpr std::uint32_t kWeatherGlobalsPtr = 0x50ebf0u;

struct render_object_init_weather_globals {
    enum class Access : unsigned {
        heap_off_r, heap_base_r, heap_off_w, alloc_size_w, zero_w, ptr_w,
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
        memory.store32(heap_off_w, kHeapOffsetGlobal, off + 0x360u);
        port.prepare_register();
        memory.store32(alloc_size_w, port.esp() + 0xcu, 0x360u);
        std::uint32_t dst = port.call_register_and_begin_zero(ptr);
        const std::uint32_t step4 = port.df_set() ? 0xfffffffcu : 4u;
        for (std::uint32_t i = 0u; i < 0xd8u; ++i) {
            memory.store32(zero_w, dst, 0u);
            port.step_stosd(dst, step4);
        }
        port.restore_edi();
        memory.store32(ptr_w, kWeatherGlobalsPtr, ptr);
        port.epilog();
        return Outcome::initialized;
    }
};

} // namespace halo2::native_render_object_init_weather_globals
