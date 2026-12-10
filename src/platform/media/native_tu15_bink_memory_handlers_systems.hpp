#pragma once
// Native TU1.5 Bink memory allocator callbacks setter (377460).
// Stores the alloc/free callback function pointers into 0x49130C and 0x491310.
#include <cstdint>

namespace halo2::native_bink_memory_handlers {

inline constexpr std::uint32_t bink_alloc_callback_global = 0x49130cu;
inline constexpr std::uint32_t bink_free_callback_global = 0x491310u;

struct bink_memory_handlers {
    enum class Access : unsigned {
        alloc_fn_arg,
        free_fn_arg,
        alloc_global_write,
        free_global_write,
    };

    enum class Outcome : unsigned {
        installed,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;
        const std::uint32_t alloc_fn = memory.load32(alloc_fn_arg, frame.alloc_arg_addr());
        const std::uint32_t free_fn = memory.load32(free_fn_arg, frame.free_arg_addr());
        memory.store32(alloc_global_write, bink_alloc_callback_global, alloc_fn);
        memory.store32(free_global_write, bink_free_callback_global, free_fn);
        frame.finish();
        return Outcome::installed;
    }
};

} // namespace halo2::native_bink_memory_handlers
