#pragma once
// Pure TU1.5 startup page-aligned memory pool allocation (149630).
#include <cstddef>
#include <cstdint>

namespace halo2::native_final_startup_alloc_pool_memory {

struct PoolHeaderPrefixLayout {
    std::uint32_t usable_size;
    std::uint32_t alignment_delta;
};
static_assert(sizeof(PoolHeaderPrefixLayout) == 0x8u);

inline constexpr std::uint32_t pool_ptr_addr = 0x48605cu;
inline constexpr std::uint32_t virtual_alloc_size = 0x106470u;
inline constexpr std::uint32_t virtual_alloc_flags = 0x101000u;
inline constexpr std::uint32_t virtual_alloc_protect = 0x4u;
inline constexpr std::uint32_t usable_pool_size = 0x105470u;
inline constexpr std::uint32_t virtual_alloc_target = 0x33b3acu;
inline constexpr std::uint32_t oom_handler_target = 0x2dbc2eu;

enum class Access : unsigned {
    null_pool_write,
    prefix_size_write,
    prefix_delta_write,
    aligned_pool_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto raw = mem.call_virtual_alloc();
        if (raw == 0u) {
            mem.mark_alloc_failed();
            mem.call_oom_handler();
            mem.template write<4>(Access::null_pool_write, pool_ptr_addr, 0u);
            mem.return_failed();
            return;
        }
        mem.mark_alloc_succeeded();
        const auto aligned = mem.align_page(raw);
        const auto delta = mem.compute_delta(aligned, raw);
        mem.template write<4>(Access::prefix_size_write, aligned - 8u, usable_pool_size);
        mem.template write<4>(Access::prefix_delta_write, aligned - 4u, delta);
        mem.template write<4>(Access::aligned_pool_write, pool_ptr_addr, aligned);
        mem.return_succeeded();
    }
};

} // namespace halo2::native_final_startup_alloc_pool_memory
