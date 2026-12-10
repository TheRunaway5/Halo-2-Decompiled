#pragma once
// Pure native logic for DirectSound SGE best-fit mapping range allocation (0x0038A407).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_alloc_mapping_range {

inline constexpr std::uint32_t kRemoveListEntryTarget = 0x383d40u;
inline constexpr std::uint32_t kInsertMappingEntryTarget = 0x38a2ddu;

struct SgeMappingEntryAlloc {
    std::uint32_t flink;
    std::uint32_t blink;
    std::uint16_t start_page;
    std::uint16_t page_count;
    std::uint32_t in_use;
    std::uint32_t owner_tag;
};
static_assert(offsetof(SgeMappingEntryAlloc, start_page) == 0x8u);
static_assert(offsetof(SgeMappingEntryAlloc, page_count) == 0xau);
static_assert(offsetof(SgeMappingEntryAlloc, in_use) == 0xcu);
static_assert(offsetof(SgeMappingEntryAlloc, owner_tag) == 0x10u);

struct SgeMappingPoolAlloc {
    std::uint32_t vtable;
    std::uint32_t active_flink;
    std::uint32_t active_blink;
    std::uint32_t free_flink;
    std::uint32_t free_blink;
    std::uint32_t entries_buf;
    std::uint32_t largest_free_ptr;
    std::uint32_t free_counter_ptr;
};
static_assert(offsetof(SgeMappingPoolAlloc, active_flink) == 0x4u);
static_assert(offsetof(SgeMappingPoolAlloc, free_flink) == 0xcu);
static_assert(offsetof(SgeMappingPoolAlloc, largest_free_ptr) == 0x18u);
static_assert(offsetof(SgeMappingPoolAlloc, free_counter_ptr) == 0x1cu);

namespace sound_sdk_alloc_mapping_range {

enum class Access : unsigned {
    largest_init_r,
    arg_req_pages_r,
    largest_count_r,
    active_first_r,
    node_in_use_r,
    node_count_r,
    best_count_r,
    node_next_r,
    best_split_count_r,
    free_head_first_r,
    split_rem_count_r,
    split_start_r,
    best_count_shrink_w,
    arg_owner_tag_r,
    best_final_count_r,
    best_in_use_w,
    best_owner_tag_w,
    counter_ptr_r,
    counter_sub_rmw_r,
    counter_sub_rmw_w,
    largest_cmp_r,
    largest_clear_rmw_r,
    largest_clear_rmw_w,
    recalc_first_r,
    recalc_in_use_r,
    recalc_largest_r,
    recalc_node_count_r,
    recalc_largest_count_r,
    recalc_largest_w,
    recalc_next_r,
};

enum class Outcome : unsigned {
    no_largest_free,
    insufficient_or_missing,
    allocated_exact,
    allocated_split,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t pool = control.prolog();
    const std::uint32_t largest = memory.load32(Access::largest_init_r, pool + std::uint32_t(offsetof(SgeMappingPoolAlloc, largest_free_ptr)));
    if (control.clear_esi_and_test_zero(largest)) {
        control.finish_no_ebx();
        return Outcome::no_largest_free;
    }

    control.push_ebx();
    const std::uint32_t req = memory.load16(Access::arg_req_pages_r, control.esp() + 0x14u);
    const std::uint32_t max_cnt = memory.load16(Access::largest_count_r, largest + std::uint32_t(offsetof(SgeMappingEntryAlloc, page_count)));
    if (control.u16_below(max_cnt, req)) {
        control.finish_with_ebx();
        return Outcome::insufficient_or_missing;
    }

    const std::uint32_t head = control.set_edx(pool + std::uint32_t(offsetof(SgeMappingPoolAlloc, active_flink)));
    std::uint32_t cur = memory.load32(Access::active_first_r, head);
    if (control.equals32(cur, head)) {
        control.finish_with_ebx();
        return Outcome::insufficient_or_missing;
    }

    std::uint32_t best = 0u;
    for (;;) {
        const std::uint32_t used = memory.load32(Access::node_in_use_r, cur + std::uint32_t(offsetof(SgeMappingEntryAlloc, in_use)));
        if (control.equals_zero32(used)) {
            const std::uint32_t cnt = memory.load16(Access::node_count_r, cur + std::uint32_t(offsetof(SgeMappingEntryAlloc, page_count)));
            if (!control.u16_below(cnt, req)) {
                bool take = control.test_zero32(best);
                if (!take) {
                    const std::uint32_t best_cnt = memory.load16(Access::best_count_r, best + std::uint32_t(offsetof(SgeMappingEntryAlloc, page_count)));
                    take = control.u16_below(cnt, best_cnt);
                }
                if (take) {
                    best = control.set_best(cur);
                }
            }
        }
        cur = memory.load32(Access::node_next_r, cur);
        if (control.equals32(cur, head)) break;
    }

    if (control.test_zero32(best)) {
        control.finish_with_ebx();
        return Outcome::insufficient_or_missing;
    }

    const std::uint32_t best_cnt = memory.load16(Access::best_split_count_r, best + std::uint32_t(offsetof(SgeMappingEntryAlloc, page_count)));
    bool did_split = false;
    if (control.u16_below(req, best_cnt)) {
        did_split = true;
        const std::uint32_t free_node = memory.load32(Access::free_head_first_r, pool + std::uint32_t(offsetof(SgeMappingPoolAlloc, free_flink)));
        const std::uint32_t rem_entry = control.call_remove_free(free_node);
        control.zero_ecx();
        const std::uint32_t orig_cnt = memory.load16(Access::split_rem_count_r, best + std::uint32_t(offsetof(SgeMappingEntryAlloc, page_count)));
        control.push_after_and_rem_count(best, orig_cnt, req);
        control.zero_ecx();
        const std::uint32_t orig_start = memory.load16(Access::split_start_r, best + std::uint32_t(offsetof(SgeMappingEntryAlloc, start_page)));
        control.call_insert_remainder(pool, rem_entry, orig_start, req);
        memory.store16(Access::best_count_shrink_w, best + std::uint32_t(offsetof(SgeMappingEntryAlloc, page_count)), req);
    }

    const std::uint32_t owner_tag = memory.load32(Access::arg_owner_tag_r, control.esp() + 0x10u);
    const std::uint32_t alloc_pages = memory.load16(Access::best_final_count_r, best + std::uint32_t(offsetof(SgeMappingEntryAlloc, page_count)));
    memory.store32(Access::best_in_use_w, best + std::uint32_t(offsetof(SgeMappingEntryAlloc, in_use)), 1u);
    memory.store32(Access::best_owner_tag_w, best + std::uint32_t(offsetof(SgeMappingEntryAlloc, owner_tag)), owner_tag);
    const std::uint32_t ctr_ptr = memory.load32(Access::counter_ptr_r, pool + std::uint32_t(offsetof(SgeMappingPoolAlloc, free_counter_ptr)));
    const std::uint32_t cur_free = memory.load32(Access::counter_sub_rmw_r, ctr_ptr);
    memory.store32(Access::counter_sub_rmw_w, ctr_ptr, control.sub32(cur_free, alloc_pages));

    const std::uint32_t cur_largest = memory.load32(Access::largest_cmp_r, pool + std::uint32_t(offsetof(SgeMappingPoolAlloc, largest_free_ptr)));
    if (control.equals32(best, cur_largest)) {
        const std::uint32_t l0 = memory.load32(Access::largest_clear_rmw_r, pool + std::uint32_t(offsetof(SgeMappingPoolAlloc, largest_free_ptr)));
        memory.store32(Access::largest_clear_rmw_w, pool + std::uint32_t(offsetof(SgeMappingPoolAlloc, largest_free_ptr)), control.clear32(l0));
        const std::uint32_t rhead = control.set_edx(pool + std::uint32_t(offsetof(SgeMappingPoolAlloc, active_flink)));
        std::uint32_t rcur = memory.load32(Access::recalc_first_r, rhead);
        while (!control.equals32(rcur, rhead)) {
            const std::uint32_t rused = memory.load32(Access::recalc_in_use_r, rcur + std::uint32_t(offsetof(SgeMappingEntryAlloc, in_use)));
            if (control.equals_zero32(rused)) {
                const std::uint32_t cand = memory.load32(Access::recalc_largest_r, pool + std::uint32_t(offsetof(SgeMappingPoolAlloc, largest_free_ptr)));
                bool replace = control.test_zero32(cand);
                if (!replace) {
                    const std::uint32_t rcnt = memory.load16(Access::recalc_node_count_r, rcur + std::uint32_t(offsetof(SgeMappingEntryAlloc, page_count)));
                    const std::uint32_t ccnt = memory.load16(Access::recalc_largest_count_r, cand + std::uint32_t(offsetof(SgeMappingEntryAlloc, page_count)));
                    replace = control.u16_above(rcnt, ccnt);
                }
                if (replace) {
                    memory.store32(Access::recalc_largest_w, pool + std::uint32_t(offsetof(SgeMappingPoolAlloc, largest_free_ptr)), rcur);
                }
            }
            rcur = memory.load32(Access::recalc_next_r, rcur);
        }
    }

    control.finish_with_ebx();
    return did_split ? Outcome::allocated_split : Outcome::allocated_exact;
}

} // namespace sound_sdk_alloc_mapping_range
} // namespace halo2::native_sound_sdk_alloc_mapping_range
