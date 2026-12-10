#pragma once
// Boundary adapter for level-handle int32 comparator, 1A6000
// (native_tu15_level_handles_cmp_gt_int32_systems.hpp).
// ABI: stdcall (a, b, ctx) -> AL = (int32(a) > int32(b)), RET 12.
// HALO2_REFERENCE_LEVEL_HANDLES_CMP_GT_INT32=1 restores the translated body.
// HALO2_VERIFY_LEVEL_HANDLES_CMP_GT_INT32=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_level_handles_cmp_gt_int32_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_level_handles_cmp_gt_int32_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_level_handles_cmp_gt_int32;
using Access = logic::level_handles_cmp_gt_int32::Access;
using Outcome = logic::level_handles_cmp_gt_int32::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LEVEL_HANDLES_CMP_GT_INT32"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LEVEL_HANDLES_CMP_GT_INT32"); return v; }
enum Branch : unsigned {
    not_greater,
    greater,
    branch_count,
};
static_assert(unsigned(Outcome::greater) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Level handles cmp gt int32"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1a6000u, 0x1a6004u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_b_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }

    bool compare_gt_and_set_al(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        const bool gt = !this->flags.zf && (this->flags.sf == this->flags.of);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (gt ? 1u : 0u);
        return gt;
    }
    void finish(std::uint32_t pop_bytes) {
        this->ret(0x1a600bu, pop_bytes);
        this->publish(0x1a600bu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_a_read) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::level_handles_cmp_gt_int32::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1a6000u, 0x1a600bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_level_handles_cmp_gt_int32_detail
