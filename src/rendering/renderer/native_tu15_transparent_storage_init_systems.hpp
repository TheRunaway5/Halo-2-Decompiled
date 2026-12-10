#pragma once
// Native TU1.5 transparent renderer storage initializer (1E0F0).
// Allocates two top-down virtual buffers (0x1C000 and 0x800 bytes) via direct
// run_33b3ac (calling 0x2DBC2E on null), initializes renderer transparent
// storage globals (0x4C2AA0..0x4C2AB1), allocates the transparent hash table
// via direct run_140c80 into 0x52DFD0, and returns whether the primary buffer
// allocation succeeded in AL.
#include <cstdint>

namespace halo2::native_transparent_storage_init {

inline constexpr std::uint32_t primary_buffer_bytes = 0x1c000u;
inline constexpr std::uint32_t secondary_buffer_bytes = 0x800u;
inline constexpr std::uint32_t alloc_flags_arg = 0x101000u;
inline constexpr std::uint32_t page_readwrite_arg = 0x4u;

inline constexpr std::uint32_t global_count_a = 0x4c2aa0u;
inline constexpr std::uint32_t global_count_b = 0x4c2aa4u;
inline constexpr std::uint32_t global_primary_buf = 0x4c2aa8u;
inline constexpr std::uint32_t global_secondary_buf = 0x4c2aacu;
inline constexpr std::uint32_t global_flag_ready = 0x4c2ab0u;
inline constexpr std::uint32_t global_flag_init = 0x4c2ab1u;
inline constexpr std::uint32_t global_allocator_ptr = 0x474cb8u;
inline constexpr std::uint32_t global_hash_table_ptr = 0x52dfd0u;

inline constexpr std::uint32_t hash_table_name_addr = 0x45c548u;
inline constexpr std::uint32_t hash_table_elem_size = 0x10u;
inline constexpr std::uint32_t hash_table_buckets = 0x1000u;
inline constexpr std::uint32_t hash_table_max_count = 0x800u;
inline constexpr std::uint32_t hash_table_hash_fn = 0x1e8a0u;
inline constexpr std::uint32_t hash_table_compare_fn = 0x1e8d0u;

inline constexpr std::uint32_t virtual_alloc_target = 0x33b3acu;
inline constexpr std::uint32_t oom_hook_target = 0x2dbc2eu;
inline constexpr std::uint32_t hash_table_alloc_target = 0x140c80u;

struct transparent_storage_init {
    enum class Access : unsigned {
        local_ok_init,
        primary_buf_write,
        primary_buf_check,
        secondary_buf_write,
        flag_init_write,
        local_ok_clear,
        allocator_ptr_read,
        count_a_write,
        count_b_write,
        flag_ready_write,
        hash_table_write,
        local_ok_read,
    };

    enum class Outcome : unsigned {
        both_allocated,
        primary_failed,
        secondary_failed,
        both_failed,
    };

    struct Kept {
        std::uint32_t ebx_val;
        std::uint32_t esi_val;
        std::uint32_t edi_val;
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.prologue_push_primary_args();
        memory.store8(local_ok_init, frame.esp_offset(0x1fu), 1u);

        Kept kept{0u, 0u, 0u};
        const std::uint32_t buf1 = frame.call_primary_alloc(kept);
        const bool ok1 = !frame.equals_u32(buf1, kept.ebx_val);
        if (!ok1) {
            frame.call_oom_1(kept);
        }

        frame.push_secondary_args(kept.ebx_val);
        memory.store32(primary_buf_write, global_primary_buf, kept.esi_val);

        const std::uint32_t buf2 = frame.call_secondary_alloc(kept);
        const bool ok2 = !frame.equals_u32(buf2, kept.ebx_val);
        if (!ok2) {
            frame.call_oom_2(kept);
        }

        const std::uint32_t stored_buf1 = memory.load32(primary_buf_check, global_primary_buf);
        const bool primary_is_null = frame.equals_u32(stored_buf1, kept.ebx_val);
        memory.store32(secondary_buf_write, global_secondary_buf, kept.esi_val);
        memory.store8(flag_init_write, global_flag_init, 1u);
        if (primary_is_null) {
            memory.store8(local_ok_clear, frame.esp_offset(0x0fu), kept.ebx_val & 0xffu);
        }

        (void)memory.load32(allocator_ptr_read, global_allocator_ptr);
        frame.push_hash_table_prefix_args();
        memory.store32(count_a_write, global_count_a, kept.ebx_val);
        memory.store32(count_b_write, global_count_b, kept.ebx_val);
        memory.store8(flag_ready_write, global_flag_ready, kept.ebx_val & 0xffu);

        const std::uint32_t htable = frame.call_hash_table_alloc(kept);
        frame.pop_edi_esi();
        memory.store32(hash_table_write, global_hash_table_ptr, htable);
        (void)memory.load8(local_ok_read, frame.esp_offset(0x7u));
        frame.epilogue();

        if (ok1 && ok2) return Outcome::both_allocated;
        if (!ok1 && ok2) return Outcome::primary_failed;
        if (ok1 && !ok2) return Outcome::secondary_failed;
        return Outcome::both_failed;
    }
};

} // namespace halo2::native_transparent_storage_init
