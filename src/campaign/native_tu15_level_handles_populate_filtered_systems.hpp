#pragma once
// Native TU1.5 filtered level-handle datum table populator (1A5F10).
// Collects scenario handles from the active metadata block ([0x4ECC1C]+0x174)
// matching the filter argument ([esp+4], arg1), sorts them via 140910 with
// comparator 1A6000, resets the destination datum table via 16E600, and
// inserts each sorted handle via 16E6A0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_level_handles_populate_filtered {

inline constexpr std::uint32_t kScenarioMetaPtrAddr = 0x4ecc1cu;
inline constexpr std::uint32_t kMapHeaderPtrAddr = 0x4ecc20u;

inline constexpr std::uint32_t kStackFrameSize = 0x50u;
inline constexpr std::uint32_t kScenarioEntryStride = 0x108u;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;
inline constexpr std::uint32_t kStackPopBytes = 8u;

inline constexpr std::uint32_t kCmpGtInt32Addr = 0x1a6000u;
inline constexpr std::uint32_t kQuicksort4Target = 0x140910u;
inline constexpr std::uint32_t kResetDatumTableTarget = 0x16e600u;
inline constexpr std::uint32_t kAllocDatumTarget = 0x16e6a0u;

struct ScenarioMeta {
    std::byte pad0[0x170];
    std::uint32_t block_present;
    std::uint32_t block_ptr;
};
static_assert(offsetof(ScenarioMeta, block_present) == 0x170u);
static_assert(offsetof(ScenarioMeta, block_ptr) == 0x174u);

struct TagBlock {
    std::int32_t count;
    std::uint32_t data_ptr;
};
static_assert(offsetof(TagBlock, count) == 0x0u);
static_assert(offsetof(TagBlock, data_ptr) == 0x4u);

struct ScenarioLevelEntry {
    std::uint32_t kind;
    std::uint32_t handle;
};
static_assert(offsetof(ScenarioLevelEntry, kind) == 0x0u);
static_assert(offsetof(ScenarioLevelEntry, handle) == 0x4u);

struct DatumTable {
    std::byte pad0[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(DatumTable, data_ptr) == 0x44u);

struct level_handles_populate_filtered {
    enum class Access : unsigned {
        map_header_init_read,
        scenario_meta_read,
        meta_present_init_read,
        meta_block_init_read,
        block_count_init_read,
        map_header_loop_read,
        meta_present_loop_read,
        meta_block_loop_read,
        block_count_check_read,
        block_data_ptr_read,
        arg_filter_read,
        entry_kind_read,
        entry_handle_read,
        collected_handle_write,
        block_count_loop_read,
        arg_table_read,
        table_data_ptr_read,
        sorted_handle_read,
        datum_handle_write,
    };

    enum class Outcome : unsigned {
        no_block,
        empty_block,
        populated_none_matched,
        populated_handles,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        const std::uint32_t map_hdr = memory.load32(Access::map_header_init_read, kMapHeaderPtrAddr);
        abi.sub_frame_and_push_ebp_esi(kStackFrameSize);
        const std::uint32_t meta = memory.load32(Access::scenario_meta_read, kScenarioMetaPtrAddr);
        std::uint32_t block = 0u;
        if (abi.init_zero_and_check_ptrs(map_hdr, meta)) {
            const std::uint32_t pres = memory.load32(Access::meta_present_init_read, meta + offsetof(ScenarioMeta, block_present));
            if (abi.is_nonzero32(pres)) {
                block = memory.load32(Access::meta_block_init_read, meta + offsetof(ScenarioMeta, block_ptr));
            } else {
                abi.zero_edx();
            }
        }
        std::uint32_t collected = 0u;
        bool had_block = false;
        bool had_entries = false;
        if (abi.zero_ebp_and_has_block(block)) {
            had_block = true;
            const std::uint32_t cnt0 = memory.load32(Access::block_count_init_read, block + offsetof(TagBlock, count));
            abi.push_ebx_and_zero();
            if (abi.is_positive32(cnt0)) {
                had_entries = true;
                std::uint32_t entry_off = abi.zero_edi();
                for (;;) {
                    const std::uint32_t mh = memory.load32(Access::map_header_loop_read, kMapHeaderPtrAddr);
                    std::uint32_t b2 = 0u;
                    if (abi.zero_ecx_and_check_ptrs(mh, meta)) {
                        const std::uint32_t p2 = memory.load32(Access::meta_present_loop_read, meta + offsetof(ScenarioMeta, block_present));
                        if (abi.is_nonzero32(p2)) {
                            b2 = memory.load32(Access::meta_block_loop_read, meta + offsetof(ScenarioMeta, block_ptr));
                        } else {
                            abi.zero_ecx();
                        }
                    }
                    std::uint32_t elem = 0u;
                    if (abi.zero_eax_and_has_block2(b2)) {
                        const std::uint32_t c2 = memory.load32(Access::block_count_check_read, b2 + offsetof(TagBlock, count));
                        if (abi.is_gt_zero_eax(c2)) {
                            const std::uint32_t data = memory.load32(Access::block_data_ptr_read, b2 + offsetof(TagBlock, data_ptr));
                            elem = abi.add_entry_offset(data, entry_off);
                        }
                    }
                    const std::uint32_t filter = memory.load32(Access::arg_filter_read, abi.esp_val() + 0x68u);
                    const std::uint32_t kind = memory.load32(Access::entry_kind_read, elem + offsetof(ScenarioLevelEntry, kind));
                    if (abi.is_equal32(kind, filter)) {
                        const std::uint32_t h = memory.load32(Access::entry_handle_read, elem + offsetof(ScenarioLevelEntry, handle));
                        if (!abi.is_equal32(h, kInvalidHandle)) {
                            memory.store32(Access::collected_handle_write, abi.esp_val() + 0x10u + collected * 4u, h);
                            collected = abi.inc_ebp();
                        }
                    }
                    const std::uint32_t cnt_cur = memory.load32(Access::block_count_loop_read, block + offsetof(TagBlock, count));
                    if (!abi.advance_scan(cnt_cur, entry_off, kScenarioEntryStride)) break;
                }
            }
            abi.pop_ebx();
        }

        abi.call_quicksort4(collected, kCmpGtInt32Addr, kQuicksort4Target);
        const std::uint32_t tbl = memory.load32(Access::arg_table_read, abi.esp_val() + 0x60u);
        abi.call_reset_table(tbl, kResetDatumTableTarget);
        if (abi.zero_edi_and_is_positive(collected)) {
            for (;;) {
                const std::uint32_t datum = abi.call_alloc_datum(tbl, kAllocDatumTarget);
                if (!abi.is_equal32(datum, kInvalidHandle)) {
                    const std::uint32_t tdata = memory.load32(Access::table_data_ptr_read, tbl + offsetof(DatumTable, data_ptr));
                    const std::uint32_t sh = memory.load32(Access::sorted_handle_read, abi.esp_val() + 0xcu + abi.edi_val() * 4u);
                    const std::uint32_t idx = abi.mask_low16(datum);
                    memory.store32(Access::datum_handle_write, tdata + idx * 8u + 4u, sh);
                }
                if (!abi.advance_insert(collected)) break;
            }
        }
        abi.finish(kStackFrameSize, kStackPopBytes);
        if (!had_block) return Outcome::no_block;
        if (!had_entries) return Outcome::empty_block;
        return (collected > 0u) ? Outcome::populated_handles : Outcome::populated_none_matched;
    }
};

} // namespace halo2::native_level_handles_populate_filtered
