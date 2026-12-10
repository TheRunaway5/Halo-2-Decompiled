#pragma once
// Boundary adapter for DirectSound object operator new, 383D5F
// (native_tu15_sound_sdk_alloc_object_systems.hpp).
// ABI: cdecl (uint32 size) -> void* (delegates to 387A32 with tag 'DSob', zero=1), RET 0.
#include "audio/native_tu15_sound_sdk_alloc_object_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_alloc_object_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_alloc_object;
using Access = logic::sound_sdk_alloc_object::Access;
using Outcome = logic::sound_sdk_alloc_object::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_ALLOC_OBJECT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_ALLOC_OBJECT"); return v; }
enum Branch : unsigned { allocated, branch_count };
static_assert(unsigned(Outcome::allocated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK alloc object"}; return v; }

inline constexpr std::uint32_t sites[]{0x383d61u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_size_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void push_zero_flag() { this->push(0x383d5fu, 1u); }
    void call_alloc(std::uint32_t bytes) {
        this->push(0x383d61u, bytes);
        this->push(0x383d65u, logic::kAllocTagDsob);
        this->call_routed(route, 0x383d6au, 0x383d6fu, logic::kAllocTrackedTarget);
    }
    void finish() {
        this->ret(0x383d6fu, 0u);
        this->publish(0x383d6fu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_alloc_object::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x383d5fu, 0x383d6fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_sdk_alloc_object_detail
