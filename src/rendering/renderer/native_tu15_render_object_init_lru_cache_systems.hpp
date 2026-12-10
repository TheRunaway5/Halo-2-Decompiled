#pragma once
// Native TU1.5 LRU cache header & embedded datum table initializer (13FC50).
// Initializes embedded datum array at cache+0x70 (16E450, 16E600), zeroes the
// 0x70-byte cache header (0x1C dwords), copies the cache name (32A4E0), stores
// callbacks/parameters, magic 0x77656565 ('eeew'), and bucket sentinels.
#include <cstddef>
#include <cstdint>

namespace halo2::native_render_object_init_lru_cache {

struct LruCacheHeaderLayout {
    std::uint8_t name[0x1f];
    std::uint8_t name_nul;
    std::uint32_t arg_20;
    std::uint32_t arg_24;
    std::uint32_t arg_28;
    std::uint32_t zero_2c;
    std::uint32_t arg_30;
    std::uint32_t arg_34;
    std::uint32_t one_38;
    std::uint32_t head_3c;
    std::uint32_t tail_40;
    std::uint32_t buckets[8];
    std::uint32_t datum_ptr;
    std::uint32_t magic;
    std::uint32_t allocator_ptr;
};
static_assert(offsetof(LruCacheHeaderLayout, name_nul) == 0x1fu);
static_assert(offsetof(LruCacheHeaderLayout, arg_20) == 0x20u);
static_assert(offsetof(LruCacheHeaderLayout, zero_2c) == 0x2cu);
static_assert(offsetof(LruCacheHeaderLayout, one_38) == 0x38u);
static_assert(offsetof(LruCacheHeaderLayout, buckets) == 0x44u);
static_assert(offsetof(LruCacheHeaderLayout, datum_ptr) == 0x64u);
static_assert(offsetof(LruCacheHeaderLayout, magic) == 0x68u);
static_assert(offsetof(LruCacheHeaderLayout, allocator_ptr) == 0x6cu);

inline constexpr std::uint32_t kDefaultAllocGlobal = 0x474cbcu;
inline constexpr std::uint32_t kLruMagic = 0x77656565u;

struct render_object_init_lru_cache {
    enum class Access : unsigned {
        default_alloc_read,
        arg_name_read,
        arg_count_read,
        arg_cache_read,
        datum_flag_write,
        arg_name2_read,
        header_zero_write,
        arg_a20_read,
        arg_a24_read,
        field_20_write,
        arg_a28_read,
        field_28_write,
        arg_a34_read,
        field_34_write,
        field_24_write,
        arg_a30_read,
        field_64_write,
        field_38_write,
        field_30_write,
        field_68_write,
        field_1f_write,
        field_2c_write,
        arg_a6c_read,
        field_6c_write,
        field_3c_write,
        field_40_write,
        bucket0_write, bucket1_write, bucket2_write, bucket3_write,
        bucket4_write, bucket5_write, bucket6_write, bucket7_write,
    };

    enum class Outcome : unsigned {
        initialized,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t def_alloc = memory.load32(default_alloc_read, kDefaultAllocGlobal);
        const std::uint32_t name_ptr = memory.load32(arg_name_read, port.esp() + 8u);
        port.save_ebx();
        const std::uint32_t count = memory.load32(arg_count_read, port.esp() + 0x18u);
        port.save_ebp();
        const std::uint32_t cache = memory.load32(arg_cache_read, port.esp() + 0xcu);
        const std::uint32_t datum = port.call_init_datum(def_alloc, name_ptr, cache);
        memory.store8(datum_flag_write, datum + 0x29u, 1u);
        port.call_datum_reset();
        const std::uint32_t name_ptr2 = memory.load32(arg_name2_read, port.esp() + 0x18u);
        std::uint32_t dst = port.begin_zero_header(name_ptr2, cache);
        const std::uint32_t step4 = port.df_set() ? 0xfffffffcu : 4u;
        for (std::uint32_t i = 0u; i < 0x1cu; ++i) {
            memory.store32(header_zero_write, dst, 0u);
            port.step_stosd(dst, step4);
        }
        port.call_strncpy();
        const std::uint32_t a20 = memory.load32(arg_a20_read, port.esp() + 0x34u);
        const std::uint32_t a24 = memory.load32(arg_a24_read, port.esp() + 0x38u);
        memory.store32(field_20_write, cache + 0x20u, a20);
        const std::uint32_t a28 = memory.load32(arg_a28_read, port.esp() + 0x3cu);
        memory.store32(field_28_write, cache + 0x28u, a28);
        const std::uint32_t a34 = memory.load32(arg_a34_read, port.esp() + 0x2cu);
        memory.store32(field_34_write, cache + 0x34u, a34);
        memory.store32(field_24_write, cache + 0x24u, a24);
        const std::uint32_t a30 = memory.load32(arg_a30_read, port.esp() + 0x28u);
        memory.store32(field_64_write, cache + 0x64u, datum);
        memory.store32(field_38_write, cache + 0x38u, 1u);
        memory.store32(field_30_write, cache + 0x30u, a30);
        memory.store32(field_68_write, cache + 0x68u, kLruMagic);
        port.pop_strncpy_args_and_zero_ecx();
        memory.store8(field_1f_write, cache + 0x1fu, 0u);
        memory.store32(field_2c_write, cache + 0x2cu, 0u);
        const std::uint32_t a6c = memory.load32(arg_a6c_read, port.esp() + 0x34u);
        memory.store32(field_6c_write, cache + 0x6cu, a6c);
        port.set_neg1();
        memory.store32(field_3c_write, cache + 0x3cu, 0xffffffffu);
        memory.store32(field_40_write, cache + 0x40u, 0xffffffffu);
        port.set_intmax_and_pop_edi_esi();
        memory.store32(bucket0_write, cache + 0x44u, 0x7fffffffu);
        memory.store32(bucket1_write, cache + 0x48u, 0x7fffffffu);
        memory.store32(bucket2_write, cache + 0x4cu, 0x7fffffffu);
        memory.store32(bucket3_write, cache + 0x50u, 0x7fffffffu);
        memory.store32(bucket4_write, cache + 0x54u, 0x7fffffffu);
        memory.store32(bucket5_write, cache + 0x58u, 0x7fffffffu);
        memory.store32(bucket6_write, cache + 0x5cu, 0x7fffffffu);
        memory.store32(bucket7_write, cache + 0x60u, 0x7fffffffu);
        port.epilog();
        (void)count;
        return Outcome::initialized;
    }
};

} // namespace halo2::native_render_object_init_lru_cache
