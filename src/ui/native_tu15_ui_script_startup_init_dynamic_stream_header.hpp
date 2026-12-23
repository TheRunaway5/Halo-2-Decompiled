#pragma once
// Boundary adapter for dynamic stream header initializer, 84890
// (native_tu15_ui_script_startup_init_dynamic_stream_header_systems.hpp).
// ABI: eax = header, ecx = backing_ptr, edi = primary_size, esi = secondary_size, RET 0.
#include "ui/native_tu15_ui_script_startup_init_dynamic_stream_header_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_init_dynamic_stream_header_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_init_dynamic_stream_header;
using Access = logic::ui_script_startup_init_dynamic_stream_header::Access;
using Outcome = logic::ui_script_startup_init_dynamic_stream_header::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_INIT_DYNAMIC_STREAM_HEADER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_INIT_DYNAMIC_STREAM_HEADER"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup init dynamic stream header"}; return v; }

inline constexpr std::uint32_t sites[]{0x8489eu, 0x848a1u, 0x848a4u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::secondary_size_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void call_reset_descriptor() {
        this->push(0x84890u, 0u);
        this->push(0x84892u, 0u);
        this->push(0x84894u, logic::kDefaultStreamMode);
        this->call(0x84896u, 0x8489bu, logic::kResetDescriptorTarget,
                   [&](State &v) { route(v, logic::kResetDescriptorTarget, 0x84896u, false); });
    }

    std::uint32_t header_ptr() const { return this->gp[eax]; }
    std::uint32_t primary_size() const { return this->gp[edi]; }
    std::uint32_t secondary_size() const { return this->gp[esi]; }

    std::uint32_t combine_sizes(std::uint32_t primary, std::uint32_t secondary) {
        this->at(0x8489bu);
        this->gp[ecx] = primary + secondary;
        return this->gp[ecx];
    }

    void finish() {
        this->ret(0x848a7u, 0u);
        this->publish(0x848a7u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_init_dynamic_stream_header::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x84890u, 0x848a7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_init_dynamic_stream_header_detail
