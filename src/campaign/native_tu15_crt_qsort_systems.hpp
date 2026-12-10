#pragma once
// Native TU1.5 MSVC CRT iterative quicksort (32B560).
// Standard cdecl qsort(base, num, width, cmp): median-of-three pivot selection,
// Hoare partitioning with equal-to-pivot trimming, manual stack of up to 30
// subpartitions, and routed short_sort (32B4F0) for subarrays of <= 8 elements.
#include <cstddef>
#include <cstdint>

namespace halo2::native_crt_qsort {

struct QsortStackFrame {
    std::byte pad0[0x10];
    std::uint32_t lo;
    std::uint32_t hi;
    std::uint32_t stkptr;
    std::uint32_t swap_rem;
    std::uint32_t lostk[30];
    std::uint32_t histk[30];
    std::uint32_t ret_addr;
    std::uint32_t base;
    std::uint32_t num;
    std::uint32_t width;
    std::uint32_t cmp;
};
static_assert(offsetof(QsortStackFrame, lo) == 0x10u);
static_assert(offsetof(QsortStackFrame, hi) == 0x14u);
static_assert(offsetof(QsortStackFrame, stkptr) == 0x18u);
static_assert(offsetof(QsortStackFrame, swap_rem) == 0x1cu);
static_assert(offsetof(QsortStackFrame, lostk) == 0x20u);
static_assert(offsetof(QsortStackFrame, histk) == 0x98u);
static_assert(offsetof(QsortStackFrame, base) == 0x114u);
static_assert(offsetof(QsortStackFrame, num) == 0x118u);
static_assert(offsetof(QsortStackFrame, width) == 0x11cu);
static_assert(offsetof(QsortStackFrame, cmp) == 0x120u);

struct crt_qsort {
    static constexpr std::uint32_t short_sort_target = 0x32b4f0u;
    static constexpr std::uint32_t frame_bytes = 0x100u;
    static constexpr std::uint32_t short_cutoff = 8u;

    enum class Access : unsigned {
        arg_num_read,
        arg_width_read,
        arg_base_read,
        stkptr_init_write,
        lo_init_write,
        hi_init_write,
        cmp_short_sort_read,
        stkptr_pop_read,
        stkptr_pop_write,
        lostk_pop_read,
        histk_pop_read,
        lo_pop_write,
        hi_pop_write,
        swap1_b_read,
        swap1_a_read,
        swap1_a_write,
        swap1_b_write,
        swap1_lo_reload,
        swap1_hi_reload,
        swap2_b_read,
        swap2_a_read,
        swap2_a_write,
        swap2_b_write,
        swap2_lo_reload,
        swap2_hi_reload,
        swap3_b_read,
        swap3_a_read,
        swap3_a_write,
        swap3_b_write,
        swap3_lo_reload,
        part_hi_reload,
        loguy_hi_read,
        swap4_width_read,
        swap4_rem_init_write,
        swap4_a_read,
        swap4_b_read,
        swap4_a_write,
        swap4_b_write,
        swap4_rem_read,
        swap4_rem_write,
        swap4_width_restore,
        eq_lo_read,
        post_eq_lo_read,
        post_eq_hi_read,
        push_left_stkptr_read,
        push_left_lo_write,
        push_left_hi_write,
        push_left_stkptr_write,
        cont_right_hi_read,
        cont_right_lo_write,
        push_right_stkptr_read,
        push_right_lo_write,
        push_right_hi_write,
        push_right_stkptr_write,
        cont_left_lo_read,
        cont_left_hi_write,
    };

    enum class Outcome : unsigned {
        trivial_count,
        zero_width,
        short_sorted_only,
        partitioned_sorted,
    };

    template<class Memory, class Port>
    static void swap_median_pair(
        Memory &memory, Port &port,
        Access read_b, Access read_a, Access write_a, Access write_b,
        std::uint32_t ptr_a, std::uint32_t ptr_b, std::uint32_t width) {
        const std::uint32_t delta = port.init_median_swap(ptr_a, ptr_b, width);
        std::uint32_t cur_b = ptr_b;
        for (;;) {
            const std::uint8_t byte_b = memory.load8(read_b, cur_b);
            const std::uint8_t byte_a = memory.load8(read_a, cur_b + delta);
            memory.store8(write_a, cur_b + delta, byte_b);
            memory.store8(write_b, cur_b, byte_a);
            if (!port.step_median_swap(cur_b)) break;
        }
    }

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t num = memory.load32(arg_num_read, port.esp_val() + 8u);
        port.sub_frame(frame_bytes);
        if (port.is_below_two(num)) {
            port.finish_trivial(frame_bytes);
            return Outcome::trivial_count;
        }

        port.push_ebp();
        std::uint32_t width = memory.load32(arg_width_read, port.esp_val() + 0x110u);
        if (port.is_zero32(width)) {
            port.finish_zero_width(frame_bytes);
            return Outcome::zero_width;
        }

        port.push_ebx();
        const std::uint32_t base = memory.load32(arg_base_read, port.esp_val() + 0x10cu);
        port.push_esi();
        std::uint32_t hi = port.compute_initial_hi(num, width, base);
        const std::uint32_t pre_edi_esp = port.esp_val();
        memory.store32(stkptr_init_write, pre_edi_esp + 0x14u, 0u);
        memory.store32(lo_init_write, pre_edi_esp + 0xcu, base);
        memory.store32(hi_init_write, pre_edi_esp + 0x10u, hi);
        port.push_edi();

        const std::uint32_t fesp = port.esp_val();
        std::uint32_t lo = base;
        Outcome outcome = Outcome::short_sorted_only;

        for (;;) {
            const std::uint32_t size = port.compute_partition_size(hi, lo, width);
            if (port.is_le_cutoff(size, short_cutoff)) {
                const std::uint32_t cmp_fn = memory.load32(
                    cmp_short_sort_read, fesp + std::uint32_t(offsetof(QsortStackFrame, cmp)));
                port.call_short_sort(cmp_fn, width, lo, hi, short_sort_target);

                const std::uint32_t sp = memory.load32(
                    stkptr_pop_read, fesp + std::uint32_t(offsetof(QsortStackFrame, stkptr)));
                const std::uint32_t next_sp = port.dec_stkptr(sp);
                memory.store32(stkptr_pop_write, fesp + std::uint32_t(offsetof(QsortStackFrame, stkptr)), next_sp);
                if (port.is_sf_set()) break;

                lo = memory.load32(
                    lostk_pop_read, fesp + std::uint32_t(offsetof(QsortStackFrame, lostk)) + next_sp * 4u);
                hi = memory.load32(
                    histk_pop_read, fesp + std::uint32_t(offsetof(QsortStackFrame, histk)) + next_sp * 4u);
                memory.store32(lo_pop_write, fesp + std::uint32_t(offsetof(QsortStackFrame, lo)), lo);
                memory.store32(hi_pop_write, fesp + std::uint32_t(offsetof(QsortStackFrame, hi)), hi);
                port.set_lo_hi(lo, hi);
                continue;
            }

            outcome = Outcome::partitioned_sorted;
            std::uint32_t mid = port.compute_mid(size, width, lo);

            if (port.call_cmp_gt(0, lo, mid)) {
                if (port.set_eax_and_ne(lo, mid)) {
                    swap_median_pair(memory, port, swap1_b_read, swap1_a_read, swap1_a_write, swap1_b_write, lo, mid, width);
                    lo = memory.load32(swap1_lo_reload, fesp + std::uint32_t(offsetof(QsortStackFrame, lo)));
                    hi = memory.load32(swap1_hi_reload, fesp + std::uint32_t(offsetof(QsortStackFrame, hi)));
                }
            }

            if (port.call_cmp_gt(1, lo, hi)) {
                if (port.set_eax_and_ne(lo, hi)) {
                    swap_median_pair(memory, port, swap2_b_read, swap2_a_read, swap2_a_write, swap2_b_write, lo, hi, width);
                    lo = memory.load32(swap2_lo_reload, fesp + std::uint32_t(offsetof(QsortStackFrame, lo)));
                    hi = memory.load32(swap2_hi_reload, fesp + std::uint32_t(offsetof(QsortStackFrame, hi)));
                }
            }

            if (port.call_cmp_gt(2, mid, hi)) {
                if (port.set_eax_and_ne(mid, hi)) {
                    swap_median_pair(memory, port, swap3_b_read, swap3_a_read, swap3_a_write, swap3_b_write, mid, hi, width);
                    lo = memory.load32(swap3_lo_reload, fesp + std::uint32_t(offsetof(QsortStackFrame, lo)));
                }
            }

            std::uint32_t loguy = lo;
            std::uint32_t higuy = memory.load32(part_hi_reload, fesp + std::uint32_t(offsetof(QsortStackFrame, hi)));

            for (;;) {
                bool scan_right_of_mid = true;
                if (port.is_unsigned_gt(mid, loguy)) {
                    for (;;) {
                        loguy = port.add_loguy(loguy, width);
                        if (!port.is_unsigned_lt(loguy, mid)) break;
                        if (port.call_cmp_gt(3, loguy, mid)) {
                            if (port.is_unsigned_gt(mid, loguy)) {
                                scan_right_of_mid = false;
                            }
                            break;
                        }
                    }
                }
                if (scan_right_of_mid) {
                    for (;;) {
                        const std::uint32_t cur_hi = memory.load32(
                            loguy_hi_read, fesp + std::uint32_t(offsetof(QsortStackFrame, hi)));
                        loguy = port.add_loguy(loguy, width);
                        if (port.is_unsigned_gt(loguy, cur_hi)) break;
                        if (port.call_cmp_gt(4, loguy, mid)) break;
                    }
                }

                for (;;) {
                    higuy = port.sub_higuy(higuy, width);
                    if (!port.is_unsigned_gt(higuy, mid)) break;
                    if (!port.call_cmp_gt(5, higuy, mid)) break;
                }

                if (port.is_unsigned_gt(loguy, higuy)) break;

                if (port.set_eax_and_zf_clear(higuy)) {
                    const std::uint32_t w_cur = memory.load32(
                        swap4_width_read, fesp + std::uint32_t(offsetof(QsortStackFrame, width)));
                    const std::uint32_t delta = port.init_part_swap(loguy, higuy);
                    memory.store32(swap4_rem_init_write, fesp + std::uint32_t(offsetof(QsortStackFrame, swap_rem)), w_cur);
                    std::uint32_t cur_hi_ptr = higuy;
                    for (;;) {
                        const std::uint8_t byte_lo = memory.load8(swap4_a_read, cur_hi_ptr + delta);
                        const std::uint8_t byte_hi = memory.load8(swap4_b_read, cur_hi_ptr);
                        memory.store8(swap4_a_write, cur_hi_ptr + delta, byte_hi);
                        memory.store8(swap4_b_write, cur_hi_ptr, byte_lo);
                        const std::uint32_t rem = memory.load32(
                            swap4_rem_read, fesp + std::uint32_t(offsetof(QsortStackFrame, swap_rem)));
                        const std::uint32_t next_rem = port.step_part_swap(cur_hi_ptr, rem);
                        memory.store32(swap4_rem_write, fesp + std::uint32_t(offsetof(QsortStackFrame, swap_rem)), next_rem);
                        if (port.is_zf_set()) break;
                    }
                    width = memory.load32(
                        swap4_width_restore, fesp + std::uint32_t(offsetof(QsortStackFrame, width)));
                }

                if (port.is_equal32(mid, higuy)) {
                    mid = port.set_mid(loguy);
                }
            }

            higuy = port.add_higuy(higuy, width);
            bool skip_second_trim = false;
            if (port.is_unsigned_lt(mid, higuy)) {
                for (;;) {
                    higuy = port.sub_higuy(higuy, width);
                    if (!port.is_unsigned_gt(higuy, mid)) break;
                    if (!port.call_cmp_eq(6, higuy, mid)) {
                        if (port.is_unsigned_lt(mid, higuy)) skip_second_trim = true;
                        break;
                    }
                }
            }

            bool reload_lo = true;
            std::uint32_t cur_lo = 0u;
            if (!skip_second_trim) {
                for (;;) {
                    cur_lo = memory.load32(eq_lo_read, fesp + std::uint32_t(offsetof(QsortStackFrame, lo)));
                    higuy = port.sub_higuy(higuy, width);
                    if (!port.is_unsigned_gt(higuy, cur_lo)) {
                        reload_lo = false;
                        break;
                    }
                    if (!port.call_cmp_eq(7, higuy, mid)) break;
                }
            }
            if (reload_lo) {
                cur_lo = memory.load32(post_eq_lo_read, fesp + std::uint32_t(offsetof(QsortStackFrame, lo)));
            }
            const std::uint32_t cur_hi = memory.load32(
                post_eq_hi_read, fesp + std::uint32_t(offsetof(QsortStackFrame, hi)));

            if (port.left_subpart_ge_right(cur_hi, loguy, higuy, cur_lo)) {
                if (port.is_unsigned_lt(cur_lo, higuy)) {
                    const std::uint32_t sp = memory.load32(
                        push_left_stkptr_read, fesp + std::uint32_t(offsetof(QsortStackFrame, stkptr)));
                    memory.store32(push_left_lo_write, fesp + std::uint32_t(offsetof(QsortStackFrame, lostk)) + sp * 4u, cur_lo);
                    memory.store32(push_left_hi_write, fesp + std::uint32_t(offsetof(QsortStackFrame, histk)) + sp * 4u, higuy);
                    const std::uint32_t next_sp = port.inc_ecx(sp);
                    memory.store32(push_left_stkptr_write, fesp + std::uint32_t(offsetof(QsortStackFrame, stkptr)), next_sp);
                }
                if (port.is_unsigned_lt(loguy, cur_hi)) {
                    hi = memory.load32(cont_right_hi_read, fesp + std::uint32_t(offsetof(QsortStackFrame, hi)));
                    memory.store32(cont_right_lo_write, fesp + std::uint32_t(offsetof(QsortStackFrame, lo)), loguy);
                    lo = loguy;
                    continue;
                }
            } else {
                if (port.is_unsigned_lt(loguy, cur_hi)) {
                    const std::uint32_t sp = memory.load32(
                        push_right_stkptr_read, fesp + std::uint32_t(offsetof(QsortStackFrame, stkptr)));
                    memory.store32(push_right_lo_write, fesp + std::uint32_t(offsetof(QsortStackFrame, lostk)) + sp * 4u, loguy);
                    memory.store32(push_right_hi_write, fesp + std::uint32_t(offsetof(QsortStackFrame, histk)) + sp * 4u, cur_hi);
                    const std::uint32_t next_sp = port.inc_ecx(sp);
                    memory.store32(push_right_stkptr_write, fesp + std::uint32_t(offsetof(QsortStackFrame, stkptr)), next_sp);
                }
                if (port.is_unsigned_lt(cur_lo, higuy)) {
                    lo = memory.load32(cont_left_lo_read, fesp + std::uint32_t(offsetof(QsortStackFrame, lo)));
                    memory.store32(cont_left_hi_write, fesp + std::uint32_t(offsetof(QsortStackFrame, hi)), higuy);
                    hi = higuy;
                    continue;
                }
            }

            const std::uint32_t sp = memory.load32(
                stkptr_pop_read, fesp + std::uint32_t(offsetof(QsortStackFrame, stkptr)));
            const std::uint32_t next_sp = port.dec_stkptr(sp);
            memory.store32(stkptr_pop_write, fesp + std::uint32_t(offsetof(QsortStackFrame, stkptr)), next_sp);
            if (port.is_sf_set()) break;

            lo = memory.load32(
                lostk_pop_read, fesp + std::uint32_t(offsetof(QsortStackFrame, lostk)) + next_sp * 4u);
            hi = memory.load32(
                histk_pop_read, fesp + std::uint32_t(offsetof(QsortStackFrame, histk)) + next_sp * 4u);
            memory.store32(lo_pop_write, fesp + std::uint32_t(offsetof(QsortStackFrame, lo)), lo);
            memory.store32(hi_pop_write, fesp + std::uint32_t(offsetof(QsortStackFrame, hi)), hi);
            port.set_lo_hi(lo, hi);
        }

        port.finish_full(frame_bytes);
        return outcome;
    }
};
} // namespace halo2::native_crt_qsort
