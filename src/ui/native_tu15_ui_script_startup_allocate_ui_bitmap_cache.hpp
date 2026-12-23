#pragma once
// Boundary adapter for UI bitmap cache buffers allocation, 168BA3
// (native_tu15_ui_script_startup_allocate_ui_bitmap_cache_systems.hpp).
// ABI: void -> allocates 0x8330 header & 16-byte-aligned 0x8000 pixels, RET 0.
#include "ui/native_tu15_ui_script_startup_allocate_ui_bitmap_cache_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_allocate_ui_bitmap_cache_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_allocate_ui_bitmap_cache;
using Access = logic::ui_script_startup_allocate_ui_bitmap_cache::Access;
using Outcome = logic::ui_script_startup_allocate_ui_bitmap_cache::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_ALLOCATE_UI_BITMAP_CACHE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_ALLOCATE_UI_BITMAP_CACHE"); return v; }
enum Branch : unsigned { allocated, branch_count };
static_assert(unsigned(Outcome::allocated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup allocate UI bitmap cache"}; return v; }

inline constexpr std::uint32_t sites[]{0x168bafu, 0x168bbfu};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::pixels_ptr_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t allocate_header() {
        this->at(0x168ba3u);
        this->gp[eax] = logic::kCacheHeaderSizeBytes;
        this->call(0x168ba8u, 0x168badu, logic::kAllocPoolTarget,
                   [&](State &v) { route(v, logic::kAllocPoolTarget, 0x168ba8u, false); });
        return this->gp[eax];
    }

    void push_align_shift() { this->push(0x168badu, logic::kCachePixelsAlignShift); }

    std::uint32_t allocate_pixels() {
        this->gp[ecx] = this->pop(0x168bb4u);
        this->at(0x168bb5u);
        this->gp[eax] = logic::kCachePixelsSizeBytes;
        this->call(0x168bbau, 0x168bbfu, logic::kAllocAlignedPoolTarget,
                   [&](State &v) { route(v, logic::kAllocAlignedPoolTarget, 0x168bbau, false); });
        return this->gp[eax];
    }

    void finish() {
        this->ret(0x168bc4u, 0u);
        this->publish(0x168bc4u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_allocate_ui_bitmap_cache::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x168ba3u, 0x168bc4u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_allocate_ui_bitmap_cache_detail
