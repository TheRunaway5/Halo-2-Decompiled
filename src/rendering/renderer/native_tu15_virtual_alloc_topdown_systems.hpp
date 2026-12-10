#pragma once
// Native TU1.5 top-down virtual buffer allocator (11F3F0).
// Invokes direct run_33b3ac(nullptr, byte_size, MEM_COMMIT|MEM_TOP_DOWN,
// PAGE_READWRITE); calls 0x2DBC2E on null result before returning the pointer.
#include <cstdint>

namespace halo2::native_virtual_alloc_topdown {

inline constexpr std::uint32_t virtual_alloc_target = 0x33b3acu;
inline constexpr std::uint32_t oom_hook_target = 0x2dbc2eu;
inline constexpr std::uint32_t page_readwrite_arg = 0x4u;
inline constexpr std::uint32_t alloc_flags_arg = 0x101000u;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct virtual_alloc_topdown {
    enum class Access : unsigned {
        size_arg_read,
    };

    enum class Outcome : unsigned {
        allocated,
        alloc_failed,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        const std::uint32_t sz = memory.load32(Access::size_arg_read, frame.esp_offset(0x4u));
        std::uint32_t ptr = frame.call_virtual_alloc(sz);
        if (!frame.test_nonzero(ptr)) {
            ptr = frame.call_oom_hook();
            frame.epilogue(ptr);
            return Outcome::alloc_failed;
        }
        frame.epilogue(ptr);
        return Outcome::allocated;
    }
};

} // namespace halo2::native_virtual_alloc_topdown
