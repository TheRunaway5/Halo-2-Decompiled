#pragma once
// Boundary adapter for profile binding bounded wide-string formatter, 142650
// (native_tu15_profile_binding_format_wide_string_systems.hpp).
// ABI: edi=dst, esi=capacity_wchars, cdecl stack (fmt, ...) -> eax, RET 0.
// Routed child: 32BFF9 (_vsnwprintf).
// HALO2_REFERENCE_PROFILE_BINDING_FORMAT_WIDE_STRING=1 restores the translated body.
// HALO2_VERIFY_PROFILE_BINDING_FORMAT_WIDE_STRING=1 records and replays against reference.
#include "input/native_tu15_profile_binding_format_wide_string_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "input/native_tu15_profile_binding_port.hpp"

namespace halo2::native_profile_binding_format_wide_string_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_profile_binding_format_wide_string;
using Access = logic::profile_binding_format_wide_string::Access;
using Outcome = logic::profile_binding_format_wide_string::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PROFILE_BINDING_FORMAT_WIDE_STRING"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PROFILE_BINDING_FORMAT_WIDE_STRING"); return v; }
enum Branch : unsigned { formatted, branch_count };
static_assert(unsigned(Outcome::formatted) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Profile binding format wide string"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x142650u, 0x142667u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::nul_terminator_write) + 1u);

template<class State, class Route, bool PublishInstructions = false>
struct Adapter : native_profile_binding_detail::Port<State, PublishInstructions> {
    Route &route;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : native_profile_binding_detail::Port<State, PublishInstructions>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }
    std::uint32_t edi_val() const { return this->gp[edi]; }
    std::uint32_t esi_val() const { return this->gp[esi]; }

    void call_vsnwprintf(std::uint32_t va_ptr, std::uint32_t fmt, std::uint32_t cap,
                         std::uint32_t dst, std::uint32_t target) {
        this->at(0x142654u);
        this->gp[eax] = va_ptr;
        this->push(0x142658u, va_ptr);
        this->push(0x142659u, fmt);
        this->at(0x14265au);
        this->gp[edx] = cap + 0xffffffffu;
        this->push(0x14265du, this->gp[edx]);
        this->push(0x14265eu, dst);
        this->call_routed(route, 0x14265fu, 0x142664u, target);
        this->at(0x142664u);
        this->gp[esp] = this->flags.plus(this->gp[esp], 0x10u, 4);
    }
    void finish() {
        this->ret(0x14266eu, 0u);
        this->publish(0x14266eu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_format_read) this->gp[ecx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::profile_binding_format_wide_string::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Route>
void run_native(State &s, Route route) {
    Adapter<State, Route, true> owner(s, nullptr, nullptr, route);
    owner.run();
}

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x142650u, 0x14266eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_profile_binding_format_wide_string_detail
