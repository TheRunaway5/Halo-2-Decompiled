#pragma once
// Boundary adapter for global UI tag datum lookup, 1410F5
// (native_tu15_ui_script_startup_resolve_global_ui_tag_datum_systems.hpp).
// ABI: cx = signed int16 index -> returns tag datum in eax, RET 0.
#include "ui/native_tu15_ui_script_startup_resolve_global_ui_tag_datum_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_resolve_global_ui_tag_datum_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_resolve_global_ui_tag_datum;
using Access = logic::ui_script_startup_resolve_global_ui_tag_datum::Access;
using Outcome = logic::ui_script_startup_resolve_global_ui_tag_datum::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_RESOLVE_GLOBAL_UI_TAG_DATUM"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_RESOLVE_GLOBAL_UI_TAG_DATUM"); return v; }
enum Branch : unsigned { empty_block, loaded_from_block, branch_count };
static_assert(unsigned(Outcome::loaded_from_block) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup resolve global UI tag datum"}; return v; }

inline constexpr std::uint32_t sites[]{0x1410f5u, 0x1410fau, 0x141103u, 0x141110u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::tag_datum_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::globals_ptr_r || a == Access::tag_table_ptr_r || a == Access::tag_datum_r) {
            this->gp[eax] = v;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool compare_count_nonzero(std::uint32_t count) {
        this->flags.minus(count, 0u, 4);
        this->at(0x141101u);
        return !this->flags.zf;
    }

    void zero_table_ptr() {
        this->at(0x14110bu);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    std::uint32_t sign_extend_index() {
        this->at(0x14110du);
        this->gp[ecx] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(this->gp[ecx] & 0xffffu)));
        return this->gp[ecx];
    }

    void finish() {
        this->ret(0x141114u, 0u);
        this->publish(0x141114u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_resolve_global_ui_tag_datum::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1410f5u, 0x141114u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ui_script_startup_resolve_global_ui_tag_datum_detail
