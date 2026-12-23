#pragma once
// Boundary adapter for vector constructor iterator, 20650
// (native_tu15_ui_script_startup_construct_array_elements_systems.hpp).
// ABI: __stdcall (base, stride, count, ctor_fn), RET 16.
#include "ui/native_tu15_ui_script_startup_construct_array_elements_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_construct_array_elements_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_construct_array_elements;
using Access = logic::ui_script_startup_construct_array_elements::Access;
using Outcome = logic::ui_script_startup_construct_array_elements::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_CONSTRUCT_ARRAY_ELEMENTS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_CONSTRUCT_ARRAY_ELEMENTS"); return v; }
enum Branch : unsigned { empty_or_negative, single_element, multiple_elements, branch_count };
static_assert(unsigned(Outcome::multiple_elements) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup construct array elements"}; return v; }

inline constexpr std::uint32_t sites[]{0x20650u, 0x20658u, 0x2065du, 0x20662u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::base_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::count_r: this->gp[eax] = v; break;
        case Access::ctor_r: this->gp[ebx] = v; break;
        case Access::stride_r: this->gp[ebp] = v; break;
        case Access::base_r: this->gp[esi] = v; break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t stack_ptr() const { return this->gp[esp]; }

    bool decrement_count_negative(std::uint32_t count) {
        this->at(0x20654u);
        this->gp[eax] = this->flags.increment(count, 4, true);
        this->at(0x20655u);
        return this->flags.sf;
    }

    void push_saved_ctor() { this->push(0x20657u, this->gp[ebx]); }
    void push_saved_stride() { this->push(0x2065cu, this->gp[ebp]); }
    void push_saved_base() { this->push(0x20661u, this->gp[esi]); }

    void begin_loop(std::uint32_t, std::uint32_t, std::uint32_t) {
        this->push(0x20666u, this->gp[edi]);
        this->at(0x20667u);
        this->gp[edi] = this->gp[eax] + 1u;
        this->at(0x2066au);
    }

    void invoke_element_ctor() {
        this->at(0x20670u);
        this->gp[ecx] = this->gp[esi];
        const std::uint32_t target = this->gp[ebx];
        this->call(0x20672u, 0x20674u, target, [&](State &v) { route(v, target, 0x20672u, false); });
    }

    bool advance_and_continue() {
        this->at(0x20674u);
        this->gp[esi] = this->flags.plus(this->gp[esi], this->gp[ebp], 4);
        this->at(0x20676u);
        this->gp[edi] = this->flags.increment(this->gp[edi], 4, true);
        this->at(0x20677u);
        return !this->flags.zf;
    }

    void finish_constructed() {
        this->gp[edi] = this->pop(0x20679u);
        this->gp[esi] = this->pop(0x2067au);
        this->gp[ebp] = this->pop(0x2067bu);
        this->gp[ebx] = this->pop(0x2067cu);
        this->ret(0x2067du, logic::kStackCleanupBytes);
        this->publish(0x2067du);
    }

    void finish_empty() {
        this->ret(0x2067du, logic::kStackCleanupBytes);
        this->publish(0x2067du);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_construct_array_elements::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x20650u, 0x2067du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_construct_array_elements_detail
