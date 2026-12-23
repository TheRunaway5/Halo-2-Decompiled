#pragma once
// Boundary adapter for formatted named datum array creation, 29FF80
// (native_tu15_ui_script_startup_create_named_datum_array_systems.hpp).
// ABI: eax = name, ebx = capacity, stack(payload_size), RET 4.
#include "ui/native_tu15_ui_script_startup_create_named_datum_array_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_create_named_datum_array_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_create_named_datum_array;
using Access = logic::ui_script_startup_create_named_datum_array::Access;
using Outcome = logic::ui_script_startup_create_named_datum_array::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_CREATE_NAMED_DATUM_ARRAY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_CREATE_NAMED_DATUM_ARRAY"); return v; }
enum Branch : unsigned { aligned_32, unaligned_default, branch_count };
static_assert(unsigned(Outcome::unaligned_default) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup create named datum array"}; return v; }

inline constexpr std::uint32_t sites[]{0x29ff9cu, 0x29ffa3u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::allocator_ptr_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::payload_size_arg_r) this->gp[eax] = v;
        else if (a == Access::allocator_ptr_r) this->gp[edi] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t stack_ptr() const { return this->gp[esp]; }

    void enter_and_format_name() {
        this->at(0x29ff80u);
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::kNameBufferBytes, 4);
        this->push(0x29ff86u, this->gp[esi]);
        this->push(0x29ff87u, this->gp[edi]);
        this->push(0x29ff88u, this->gp[eax]);
        this->push(0x29ff89u, logic::kNameFormatStringAddr);
        this->at(0x29ff8eu);
        this->gp[edi] = logic::kNameBufferBytes;
        this->at(0x29ff93u);
        this->gp[esi] = this->gp[esp] + 0x10u;
        this->call(0x29ff97u, 0x29ff9cu, logic::kFormatStringTarget,
                   [&](State &v) { route(v, logic::kFormatStringTarget, 0x29ff97u, false); });
    }

    std::uint32_t add_overhead_and_cleanup_format(std::uint32_t payload_size) {
        this->at(0x29ffa9u);
        this->gp[eax] = this->flags.plus(payload_size, logic::kHeaderOverheadBytes, 4);
        this->at(0x29ffacu);
        this->gp[esp] = this->flags.plus(this->gp[esp], 8u, 4);
        return this->gp[eax];
    }

    bool compare_is_cache_aligned_size(std::uint32_t total_elem) {
        this->at(0x29ffafu);
        this->flags.minus(total_elem, logic::kCacheLineThresholdBytes, 4);
        this->at(0x29ffb2u);
        return this->flags.zf;
    }

    void call_allocate_aligned(std::uint32_t total_elem) {
        this->push(0x29ffb4u, logic::kAlignedShift);
        this->push(0x29ffb6u, total_elem);
        this->at(0x29ffb7u);
        this->gp[ecx] = this->gp[esi];
        this->push(0x29ffb9u, this->gp[ecx]);
        this->at(0x29ffbau);
        this->gp[eax] = this->gp[ebx];
        this->call(0x29ffbcu, 0x29ffc1u, logic::kAllocateDatumArrayTarget,
                   [&](State &v) { route(v, logic::kAllocateDatumArrayTarget, 0x29ffbcu, false); });
        this->gp[edi] = this->pop(0x29ffc1u);
        this->gp[esi] = this->pop(0x29ffc2u);
        this->at(0x29ffc3u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kNameBufferBytes, 4);
        this->ret(0x29ffc9u, logic::kStackCleanupBytes);
        this->publish(0x29ffc9u);
    }

    void call_allocate_default(std::uint32_t total_elem) {
        this->push(0x29ffccu, logic::kDefaultShift);
        this->push(0x29ffceu, total_elem);
        this->at(0x29ffcfu);
        this->gp[edx] = this->gp[esp] + 0x10u;
        this->push(0x29ffd3u, this->gp[edx]);
        this->at(0x29ffd4u);
        this->gp[eax] = this->gp[ebx];
        this->call(0x29ffd6u, 0x29ffdbu, logic::kAllocateDatumArrayTarget,
                   [&](State &v) { route(v, logic::kAllocateDatumArrayTarget, 0x29ffd6u, false); });
        this->gp[edi] = this->pop(0x29ffdbu);
        this->gp[esi] = this->pop(0x29ffdcu);
        this->at(0x29ffddu);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kNameBufferBytes, 4);
        this->ret(0x29ffe3u, logic::kStackCleanupBytes);
        this->publish(0x29ffe3u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_create_named_datum_array::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x29ff80u, 0x29ffe3u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_create_named_datum_array_detail
