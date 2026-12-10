#pragma once
// Pure TU1.5 DSP contiguous pool release wrapper (3879B3).
#include <cstdint>

namespace halo2::native_sound_dsp_image_free_pool {

inline constexpr std::uint32_t query_alloc_size_iat_addr = 0x41b7ecu;
inline constexpr std::uint32_t pool_allocated_counter_ptr_addr = 0x3912a4u;
inline constexpr std::uint32_t free_contig_iat_addr = 0x41b798u;

enum class Access : unsigned {
    arg_ptr_read,
    query_fn_read,
    counter_ptr_read,
    counter_read,
    counter_write,
    free_fn_read,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto ptr = mem.template read<4>(Access::arg_ptr_read, mem.esp_off(4u));
        mem.push_arg(ptr);
        const auto qfn = mem.template read<4>(Access::query_fn_read, query_alloc_size_iat_addr);
        const auto freed_bytes = mem.call_query_size(qfn);
        const auto ctr_ptr = mem.template read<4>(Access::counter_ptr_read, pool_allocated_counter_ptr_addr);
        const auto cur_bytes = mem.template read<4>(Access::counter_read, ctr_ptr);
        const auto next_bytes = mem.sub_bytes(cur_bytes, freed_bytes);
        mem.template write<4>(Access::counter_write, ctr_ptr, next_bytes);
        const auto free_fn = mem.template read<4>(Access::free_fn_read, free_contig_iat_addr);
        mem.tail_call_free(free_fn);
    }
};

} // namespace halo2::native_sound_dsp_image_free_pool
