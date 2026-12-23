#pragma once
// Boundary adapter for bounded string formatter, 11F390
// (native_tu15_ui_script_startup_format_bounded_string_systems.hpp).
// ABI: esi = buffer, edi = capacity, stack(format, ...), RET 0, returns esi.
#include "ui/native_tu15_ui_script_startup_format_bounded_string_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_format_bounded_string_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_format_bounded_string;
using Access = logic::ui_script_startup_format_bounded_string::Access;
using Outcome = logic::ui_script_startup_format_bounded_string::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_FORMAT_BOUNDED_STRING"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_FORMAT_BOUNDED_STRING"); return v; }
enum Branch : unsigned { formatted, branch_count };
static_assert(unsigned(Outcome::formatted) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup format bounded string"}; return v; }

inline constexpr std::uint32_t sites[]{0x11f390u, 0x11f3a7u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::null_terminator_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::format_arg_r) this->gp[ecx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t stack_ptr() const { return this->gp[esp]; }
    std::uint32_t buffer_base() const { return this->gp[esi]; }
    std::uint32_t buffer_capacity() const { return this->gp[edi]; }

    void call_vsnprintf(std::uint32_t fmt, std::uint32_t varargs) {
        this->at(0x11f394u);
        this->gp[eax] = varargs;
        this->push(0x11f398u, varargs);
        this->push(0x11f399u, fmt);
        this->at(0x11f39au);
        this->gp[edx] = this->gp[edi] - 1u;
        this->push(0x11f39du, this->gp[edx]);
        this->push(0x11f39eu, this->gp[esi]);
        this->call(0x11f39fu, 0x11f3a4u, logic::kVsnprintfTarget,
                   [&](State &v) { route(v, logic::kVsnprintfTarget, 0x11f39fu, false); });
        this->at(0x11f3a4u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kVsnprintfArgBytes, 4);
    }

    void finish() {
        this->at(0x11f3acu);
        this->gp[eax] = this->gp[esi];
        this->ret(0x11f3aeu, 0u);
        this->publish(0x11f3aeu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_format_bounded_string::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x11f390u, 0x11f3aeu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_format_bounded_string_detail
