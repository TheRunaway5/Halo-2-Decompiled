#pragma once
// Native TU1.5 sound DMA allocation counter reset (387BB5).
// Points the active DMA allocation byte counter global (0x3912A0) back to the
// default counter slot at 0x390BC4.
#include <cstdint>

namespace halo2::native_sound_dma_counter_init {

inline constexpr std::uint32_t dma_counter_ptr_global = 0x3912a0u;
inline constexpr std::uint32_t default_dma_counter_addr = 0x390bc4u;

struct sound_dma_counter_init {
    enum class Access : unsigned {
        counter_ptr_write,
    };

    enum class Outcome : unsigned {
        initialized,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        memory.store32(Access::counter_ptr_write, dma_counter_ptr_global, default_dma_counter_addr);
        frame.return_done();
        return Outcome::initialized;
    }
};

} // namespace halo2::native_sound_dma_counter_init
