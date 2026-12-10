#pragma once
// Native TU1.5 startup sound cache storage allocator (21EFE0).
// Allocates two sound cache structures (0x208C datum table -> 0x50EBDC, 0x30FC
// cache block -> 0x50EBE4) via the allocator at 0x474CB8, initializes them via
// 0x16E450 and 0x13FC50, then carves a 3 MiB physical cache region from
// 0x4F2D10[idx] (bounded by 0x4F2CFC[idx]), commits via 2DB4CA, and stores 0x50EBE0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_startup_sound_alloc_cache_storage {

struct AllocatorObject {
    std::uint32_t vtable;
};
static_assert(offsetof(AllocatorObject, vtable) == 0x0u);

struct SoundCacheDatumTable {
    std::byte pad0[0x2a];
    std::uint8_t flags;
};
static_assert(offsetof(SoundCacheDatumTable, flags) == 0x2au);

struct SoundCacheBlockHeader {
    std::byte pad0[0x2c];
    std::uint32_t mode;
};
static_assert(offsetof(SoundCacheBlockHeader, mode) == 0x2cu);

struct startup_sound_alloc_cache_storage {
    static constexpr std::uint32_t allocator_global = 0x474cb8u;
    static constexpr std::uint32_t datum_table_global = 0x50ebdcu;
    static constexpr std::uint32_t cache_block_global = 0x50ebe4u;
    static constexpr std::uint32_t cache_mem_global = 0x50ebe0u;
    static constexpr std::uint32_t pool_index_global = 0x4f2cf0u;
    static constexpr std::uint32_t pool_top_array = 0x4f2d10u;
    static constexpr std::uint32_t pool_floor_array = 0x4f2cfcu;
    static constexpr std::uint32_t table_alloc_bytes = 0x208cu;
    static constexpr std::uint32_t block_alloc_bytes = 0x30fcu;
    static constexpr std::uint32_t region_bytes = 0x300000u;
    static constexpr std::uint32_t table_name = 0x46335cu;
    static constexpr std::uint32_t block_name = 0x463348u;
    static constexpr std::uint32_t cb_a = 0x21f3b0u;
    static constexpr std::uint32_t cb_b = 0x21f3f0u;
    static constexpr std::uint32_t init_table_target = 0x16e450u;
    static constexpr std::uint32_t init_block_target = 0x13fc50u;
    static constexpr std::uint32_t commit_target = 0x2db4cau;

    enum class Access : unsigned {
        allocator1_read,
        vtable1_read,
        alloc1_fn_read,
        table_flags_read,
        table_flags_write,
        allocator2_read,
        vtable2_read,
        datum_table_write,
        alloc2_fn_read,
        block_mode_write,
        pool_index_read,
        pool_top_read,
        pool_floor_read,
        cache_block_write,
        pool_top_write,
        cache_mem_write_esi,
        cache_mem_write_zero,
    };

    enum class Outcome : unsigned {
        pool_underflow,
        pool_zero_base,
        first_null_carved,
        both_allocated_carved,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t alloc1 = memory.load32(allocator1_read, allocator_global);
        const std::uint32_t vt1 = memory.load32(
            vtable1_read, alloc1 + std::uint32_t(offsetof(AllocatorObject, vtable)));
        port.push_esi_edi_and_alloc1_arg(table_alloc_bytes, alloc1);
        const std::uint32_t fn1 = memory.load32(alloc1_fn_read, vt1);
        const std::uint32_t table = port.call_alloc1(fn1);

        const bool first_ok = port.is_nonzero_esi(table);
        if (first_ok) {
            port.call_init_table(alloc1, table_name, table, 0x10u, 0x200u, init_table_target);
            const std::uint32_t flag_addr = table + std::uint32_t(offsetof(SoundCacheDatumTable, flags));
            const std::uint8_t cur = memory.load8(table_flags_read, flag_addr);
            const std::uint8_t updated = port.or_byte_flag(cur, 4u);
            memory.store8(table_flags_write, flag_addr, updated);
            port.pop_ebx();
        }

        const std::uint32_t alloc2 = memory.load32(allocator2_read, allocator_global);
        const std::uint32_t vt2 = memory.load32(
            vtable2_read, alloc2 + std::uint32_t(offsetof(AllocatorObject, vtable)));
        port.push_alloc2_arg(block_alloc_bytes);
        memory.store32(datum_table_write, datum_table_global, table);
        port.set_edi(alloc2);
        const std::uint32_t fn2 = memory.load32(alloc2_fn_read, vt2);
        const std::uint32_t block = port.call_alloc2(fn2);

        port.call_init_block(alloc2, cb_a, cb_b, block_name, block, init_block_target);
        memory.store32(block_mode_write, block + std::uint32_t(offsetof(SoundCacheBlockHeader, mode)), 2u);

        const std::uint32_t pool_idx = memory.load32(pool_index_read, pool_index_global);
        const std::uint32_t top_addr = pool_top_array + pool_idx * 4u;
        const std::uint32_t top = memory.load32(pool_top_read, top_addr);
        const std::uint32_t floor = memory.load32(pool_floor_read, pool_floor_array + pool_idx * 4u);
        port.set_top_slot_addr(top_addr);
        memory.store32(cache_block_write, cache_block_global, block);

        std::uint32_t candidate = 0u;
        if (!port.carve_and_check_floor(top, region_bytes, floor, candidate)) {
            port.pop_edi_at_a3();
            memory.store32(cache_mem_write_esi, cache_mem_global, 0u);
            port.finish_at_a3();
            return Outcome::pool_underflow;
        }

        const bool candidate_nz = port.is_nonzero32(candidate);
        memory.store32(pool_top_write, top_addr, candidate);
        if (!candidate_nz) {
            port.pop_edi_at_ac();
            memory.store32(cache_mem_write_zero, cache_mem_global, candidate);
            port.finish_at_ac();
            return Outcome::pool_zero_base;
        }

        const std::uint32_t mapped = port.set_high_bit_to_esi(candidate);
        if (port.is_zf_clear()) {
            port.call_commit(4u, region_bytes, mapped, commit_target);
        }

        port.pop_edi_at_a3();
        memory.store32(cache_mem_write_esi, cache_mem_global, mapped);
        port.finish_at_a3();
        return first_ok ? Outcome::both_allocated_carved : Outcome::first_null_carved;
    }
};
} // namespace halo2::native_startup_sound_alloc_cache_storage
