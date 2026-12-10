#pragma once
// Native TU1.5 campaign level-handle datum table populator (1A6020).
// Collects valid campaign level handles (and co-op-flagged subset), sorts them,
// resets and populates the target datum table, sorts the co-op subset, and marks
// co-op entries via binary search over allocated datum bitmap slots.
#include <cstddef>
#include <cstdint>

namespace halo2::native_level_handles_populate_campaign {

struct ScenarioMetadataHeader {
    std::byte pad0[0x178];
    std::uint32_t campaign_present;
    std::uint32_t campaign_block;
};
static_assert(offsetof(ScenarioMetadataHeader, campaign_present) == 0x178u);
static_assert(offsetof(ScenarioMetadataHeader, campaign_block) == 0x17cu);

struct CampaignBlockHeader {
    std::byte pad0[0x10];
    std::uint32_t count;
    std::uint32_t data;
};
static_assert(offsetof(CampaignBlockHeader, count) == 0x10u);
static_assert(offsetof(CampaignBlockHeader, data) == 0x14u);

struct CampaignLevelEntry {
    std::uint32_t handle;
    std::byte pad1[0xc4c];
    std::uint8_t coop_flags;
    std::byte pad2[0x13];
};
static_assert(offsetof(CampaignLevelEntry, handle) == 0x0u);
static_assert(offsetof(CampaignLevelEntry, coop_flags) == 0xc50u);
static_assert(sizeof(CampaignLevelEntry) == 0xc64u);

struct LevelHandleDatumTable {
    std::byte pad0[0x24];
    std::uint32_t datum_size;
    std::byte pad1[0x10];
    std::uint32_t max_used;
    std::byte pad2[0x8];
    std::uint32_t data;
    std::uint32_t bitmap;
};
static_assert(offsetof(LevelHandleDatumTable, datum_size) == 0x24u);
static_assert(offsetof(LevelHandleDatumTable, max_used) == 0x38u);
static_assert(offsetof(LevelHandleDatumTable, data) == 0x44u);
static_assert(offsetof(LevelHandleDatumTable, bitmap) == 0x48u);

struct LevelHandleDatum {
    std::byte pad0[0x2];
    std::uint8_t is_coop;
    std::byte pad1[0x1];
    std::uint32_t handle;
};
static_assert(offsetof(LevelHandleDatum, is_coop) == 0x2u);
static_assert(offsetof(LevelHandleDatum, handle) == 0x4u);
static_assert(sizeof(LevelHandleDatum) == 0x8u);

struct level_handles_populate_campaign {
    static constexpr std::uint32_t scenario_meta_global = 0x4ecc1cu;
    static constexpr std::uint32_t qsort_target = 0x32b560u;
    static constexpr std::uint32_t qsort_cmp = 0x1a61e0u;
    static constexpr std::uint32_t reset_table_target = 0x16e600u;
    static constexpr std::uint32_t alloc_datum_target = 0x16e6a0u;
    static constexpr std::uint32_t quicksort4_target = 0x140910u;
    static constexpr std::uint32_t quicksort4_cmp = 0x1a6000u;
    static constexpr std::uint32_t bsearch_target = 0x140850u;
    static constexpr std::uint32_t bsearch_cmp = 0x1a6010u;
    static constexpr std::uint32_t invalid_handle = 0xffffffffu;
    static constexpr std::uint32_t frame_bytes = 0x198u;
    static constexpr std::uint32_t pop_bytes = 4u;

    enum class Access : unsigned {
        scenario_meta_init_read,
        campaign_present_init_read,
        arg_table_init_read,
        campaign_block_init_read,
        coop_count_init_write,
        block_count_init_read,
        campaign_present_cache_read,
        present_cache_write,
        scenario_meta_loop_read,
        present_cache_read,
        campaign_block_loop_read,
        block2_count_cmp_read,
        block2_data_read,
        entry_handle_read,
        all_handle_write,
        entry_coop_flag_read,
        coop_count_read,
        entry_handle_reread,
        coop_count_inc_write,
        arg_table_reload_read,
        coop_handle_write,
        block_count_loop_read,
        table_data_insert_read,
        sorted_handle_read,
        datum_handle_write,
        coop_count_sort_read,
        table_max_used_head_read,
        table_bitmap_ptr_read,
        table_bitmap_word_read,
        table_max_used_scan_read,
        table_datum_size_read,
        table_data_mark_read,
        datum_handle_lookup_read,
        coop_count_search_read,
        datum_coop_flag_write,
    };

    enum class Outcome : unsigned {
        no_block,
        empty_block,
        populated_no_coop_marked,
        populated_coop_marked,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        std::uint32_t meta = memory.load32(scenario_meta_init_read, scenario_meta_global);
        const std::uint32_t present_init = memory.load32(
            campaign_present_init_read, meta + std::uint32_t(offsetof(ScenarioMetadataHeader, campaign_present)));
        port.sub_frame_and_push_ebx(frame_bytes);
        std::uint32_t table = memory.load32(arg_table_init_read, port.esp_val() + 0x1a0u);
        const bool has_present = port.push_callee_saved_and_test_present(present_init);
        std::uint32_t block = 0u;
        if (has_present) {
            block = memory.load32(
                campaign_block_init_read, meta + std::uint32_t(offsetof(ScenarioMetadataHeader, campaign_block)));
        } else {
            port.zero_edi();
        }

        const bool has_block = port.zero_all_count_and_test_block(block);
        const std::uint32_t frame_esp = port.esp_val();
        memory.store32(coop_count_init_write, frame_esp + 0x14u, 0u);

        std::uint32_t all_count = 0u;
        Outcome outcome = Outcome::no_block;

        if (has_block) {
            const std::uint32_t count_init = memory.load32(
                block_count_init_read, block + std::uint32_t(offsetof(CampaignBlockHeader, count)));
            if (port.zero_i_and_is_positive(count_init)) {
                outcome = Outcome::populated_no_coop_marked;
                const std::uint32_t cached_present = memory.load32(
                    campaign_present_cache_read,
                    meta + std::uint32_t(offsetof(ScenarioMetadataHeader, campaign_present)));
                memory.store32(present_cache_write, frame_esp + 0x10u, cached_present);

                std::uint32_t byte_off = 0u;
                bool first = true;
                for (;;) {
                    if (!first) {
                        meta = memory.load32(scenario_meta_loop_read, scenario_meta_global);
                    }
                    first = false;

                    const std::uint32_t pres = memory.load32(present_cache_read, frame_esp + 0x10u);
                    std::uint32_t blk2 = 0u;
                    if (port.is_nonzero32(pres)) {
                        blk2 = memory.load32(
                            campaign_block_loop_read,
                            meta + std::uint32_t(offsetof(ScenarioMetadataHeader, campaign_block)));
                    } else {
                        port.zero_ecx();
                    }

                    std::uint32_t entry = 0u;
                    if (port.zero_eax_and_is_nonzero(blk2)) {
                        const std::uint32_t cnt2 = memory.load32(
                            block2_count_cmp_read, blk2 + std::uint32_t(offsetof(CampaignBlockHeader, count)));
                        if (port.is_gt_zero_eax(cnt2)) {
                            const std::uint32_t data_ptr = memory.load32(
                                block2_data_read, blk2 + std::uint32_t(offsetof(CampaignBlockHeader, data)));
                            entry = port.add_entry_offset(data_ptr, byte_off);
                        }
                    }

                    const std::uint32_t handle = memory.load32(
                        entry_handle_read, entry + std::uint32_t(offsetof(CampaignLevelEntry, handle)));
                    if (!port.is_equal32(handle, invalid_handle)) {
                        memory.store32(all_handle_write, frame_esp + 0xe0u + all_count * 4u, handle);
                        const std::uint8_t flags = memory.load8(
                            entry_coop_flag_read, entry + std::uint32_t(offsetof(CampaignLevelEntry, coop_flags)));
                        all_count = port.inc_all_count();
                        if (port.has_coop_bit(flags)) {
                            const std::uint32_t coop_idx = memory.load32(coop_count_read, frame_esp + 0x14u);
                            const std::uint32_t handle2 = memory.load32(
                                entry_handle_reread, entry + std::uint32_t(offsetof(CampaignLevelEntry, handle)));
                            const std::uint32_t next_coop = port.copy_coop_idx_and_inc(coop_idx);
                            memory.store32(coop_count_inc_write, frame_esp + 0x14u, next_coop);
                            table = memory.load32(arg_table_reload_read, frame_esp + 0x1acu);
                            memory.store32(coop_handle_write, frame_esp + 0x18u + coop_idx * 4u, handle2);
                        }
                    }

                    const std::uint32_t total = memory.load32(
                        block_count_loop_read, block + std::uint32_t(offsetof(CampaignBlockHeader, count)));
                    if (!port.advance_scan(total, byte_off, std::uint32_t(sizeof(CampaignLevelEntry)))) break;
                }
            } else {
                outcome = Outcome::empty_block;
            }
        }

        port.call_qsort(all_count, qsort_cmp, qsort_target);
        port.call_reset_table(table, reset_table_target);

        if (port.zero_edi_and_is_positive(all_count)) {
            for (std::uint32_t idx = 0u;;) {
                const std::uint32_t datum_handle = port.call_alloc_datum(table, alloc_datum_target);
                if (!port.is_equal32(datum_handle, invalid_handle)) {
                    const std::uint32_t tdata = memory.load32(
                        table_data_insert_read, table + std::uint32_t(offsetof(LevelHandleDatumTable, data)));
                    const std::uint32_t sorted_h = memory.load32(sorted_handle_read, frame_esp + 0xe0u + idx * 4u);
                    const std::uint32_t slot = port.mask_low16(datum_handle);
                    memory.store32(
                        datum_handle_write,
                        tdata + slot * std::uint32_t(sizeof(LevelHandleDatum))
                            + std::uint32_t(offsetof(LevelHandleDatum, handle)),
                        sorted_h);
                }
                if (!port.advance_insert(all_count)) break;
                ++idx;
            }
        }

        port.push_quicksort4_args(quicksort4_cmp);
        const std::uint32_t coop_count_sort = memory.load32(coop_count_sort_read, port.esp_val() + 0x20u);
        port.call_quicksort4(coop_count_sort, quicksort4_target);

        std::uint32_t cur = port.init_bitmap_cursor();
        for (;;) {
            std::uint32_t next_idx = port.next_bitmap_index(cur);
            if (port.is_negative32(next_idx)) break;
            const std::uint32_t max_used0 = memory.load32(
                table_max_used_head_read, table + std::uint32_t(offsetof(LevelHandleDatumTable, max_used)));
            if (!port.is_signed_lt(next_idx, max_used0)) break;
            const std::uint32_t bitmap = memory.load32(
                table_bitmap_ptr_read, table + std::uint32_t(offsetof(LevelHandleDatumTable, bitmap)));

            bool found_bit = false;
            for (;;) {
                const std::uint32_t mask = port.compute_bit_mask(next_idx);
                const std::uint32_t word_idx = port.compute_word_index(next_idx);
                const std::uint32_t word = memory.load32(table_bitmap_word_read, bitmap + word_idx * 4u);
                if (port.test_bit_set(word, mask)) {
                    found_bit = true;
                    break;
                }
                const std::uint32_t max_used = memory.load32(
                    table_max_used_scan_read, table + std::uint32_t(offsetof(LevelHandleDatumTable, max_used)));
                if (!port.inc_bitmap_index_lt(next_idx, max_used)) break;
            }
            if (!found_bit) break;
            if (port.is_equal32(next_idx, invalid_handle)) break;

            const std::uint32_t datum_size = memory.load32(
                table_datum_size_read, table + std::uint32_t(offsetof(LevelHandleDatumTable, datum_size)));
            const std::uint32_t tdata = memory.load32(
                table_data_mark_read, table + std::uint32_t(offsetof(LevelHandleDatumTable, data)));
            std::uint32_t datum_ptr = 0u;
            if (!port.compute_datum_ptr_and_advance_cursor(datum_size, next_idx, tdata, cur, datum_ptr)) break;

            const std::uint32_t d_handle = memory.load32(
                datum_handle_lookup_read, datum_ptr + std::uint32_t(offsetof(LevelHandleDatum, handle)));
            port.push_bsearch_args(bsearch_cmp, d_handle);
            const std::uint32_t coop_count_bs = memory.load32(coop_count_search_read, port.esp_val() + 0x24u);
            const std::uint32_t found = port.call_bsearch(coop_count_bs, bsearch_target);
            if (!port.is_equal32(found, invalid_handle)) {
                memory.store8(
                    datum_coop_flag_write, datum_ptr + std::uint32_t(offsetof(LevelHandleDatum, is_coop)), 1u);
                if (outcome == Outcome::populated_no_coop_marked) outcome = Outcome::populated_coop_marked;
            }
        }

        port.finish(frame_bytes, pop_bytes);
        return outcome;
    }
};
} // namespace halo2::native_level_handles_populate_campaign
