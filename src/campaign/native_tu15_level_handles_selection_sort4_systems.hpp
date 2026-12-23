#pragma once
// Native TU1.5 4-byte element selection sort helper (140BC0).
// Sorts the inclusive dword range [lo, hi] in ascending order using an indirect
// stdcall comparator cmp(cand, best, ctx) -> AL != 0 if cand > best, swapping
// the maximum element into hi on each pass.
#include <cstdint>

namespace halo2::native_level_handles_selection_sort4 {

inline constexpr std::uint32_t kArgLoEarlyOff = 0x8u;
inline constexpr std::uint32_t kArgCtxLoopOff = 0x1cu;
inline constexpr std::uint32_t kArgCmpLoopOff = 0x24u;
inline constexpr std::uint32_t kElementStride = 4u;
inline constexpr std::uint32_t kStackPopBytes = 12u;

struct level_handles_selection_sort4 {
    enum class Access : unsigned {
        arg_lo_read,
        arg_ctx_read,
        best_val_read,
        cand_val_read,
        arg_cmp_fn_read,
        swap_hi_read,
        swap_best_read,
        swap_best_write,
        swap_hi_write,
    };

    enum class Outcome : unsigned {
        empty_or_single,
        sorted_range,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        abi.push_ebp();
        const std::uint32_t lo = memory.load32(Access::arg_lo_read, abi.esp_val() + kArgLoEarlyOff);
        std::uint32_t hi = abi.push_edi_and_set_hi();
        if (!abi.has_more_than_one(hi, lo)) {
            abi.finish_early(kStackPopBytes);
            return Outcome::empty_or_single;
        }
        abi.push_ebx_esi();
        for (;;) {
            std::uint32_t cur = abi.init_scan(lo);
            std::uint32_t best = lo;
            if (abi.init_scan_has_work(cur, hi, best)) {
                for (;;) {
                    const std::uint32_t ctx = memory.load32(Access::arg_ctx_read, abi.esp_val() + kArgCtxLoopOff);
                    const std::uint32_t best_val = memory.load32(Access::best_val_read, best);
                    const std::uint32_t cand_val = memory.load32(Access::cand_val_read, cur);
                    if (!abi.try_compare(ctx, best_val, cand_val)) {
                        abi.push_cmp_args(ctx, best_val, cand_val);
                        const auto cmp_fn = memory.load32(Access::arg_cmp_fn_read, abi.esp_val() + kArgCmpLoopOff);
                        abi.call_cmp(cmp_fn);
                    }
                    abi.update_best(cur, best);
                    if (!abi.advance_scan(cur, hi, kElementStride)) break;
                }
            }
            const std::uint32_t hi_val = memory.load32(Access::swap_hi_read, hi);
            const std::uint32_t best_val = memory.load32(Access::swap_best_read, best);
            memory.store32(Access::swap_best_write, best, hi_val);
            memory.store32(Access::swap_hi_write, hi, best_val);
            if (!abi.retreat_hi(hi, lo, kElementStride)) break;
        }
        abi.finish_sorted(kStackPopBytes);
        return Outcome::sorted_range;
    }
};

} // namespace halo2::native_level_handles_selection_sort4
