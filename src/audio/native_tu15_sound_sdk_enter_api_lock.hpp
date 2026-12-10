#pragma once
// Boundary adapter for DirectSound API critical-section acquisition, 383F7E
// (native_tu15_sound_sdk_enter_api_lock_systems.hpp).
// ABI: void -> BOOL (0 if fs:[0x24] != 0 else calls [0x41B680](0x390BF8) and returns 1), RET 0.
#include "audio/native_tu15_sound_sdk_enter_api_lock_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_enter_api_lock_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_enter_api_lock;
using Access = logic::sound_sdk_enter_api_lock::Access;
using Outcome = logic::sound_sdk_enter_api_lock::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_ENTER_API_LOCK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_ENTER_API_LOCK"); return v; }
enum Branch : unsigned { elevated_irql_skipped, acquired_lock, branch_count };
static_assert(unsigned(Outcome::acquired_lock) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK enter API lock"}; return v; }

inline constexpr std::uint32_t sites[]{0x383f7eu, 0x383f92u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::enter_cs_fn_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t fs_base() const { return this->s.fs_base; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::irql_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool test_zero8(std::uint32_t v) {
        this->flags.logic((v & 0xffu) & (v & 0xffu), 1);
        return this->flags.zf;
    }
    void return_false() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->ret(0x383f8cu, 0u);
        this->publish(0x383f8cu);
    }
    void push_cs_addr(std::uint32_t addr) { this->push(0x383f8du, addr); }
    void call_enter_cs(std::uint32_t target) { this->call_routed(route, 0x383f92u, 0x383f98u, target); }
    void return_true() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        this->ret(0x383f9bu, 0u);
        this->publish(0x383f9bu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_enter_api_lock::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x383f7eu, 0x383f9bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_sdk_enter_api_lock_detail
