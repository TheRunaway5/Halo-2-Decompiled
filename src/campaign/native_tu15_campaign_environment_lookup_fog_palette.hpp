#pragma once
// Boundary adapter for scenario atmospheric fog palette lookup, 1343B0.
#include "campaign/native_tu15_campaign_environment_lookup_fog_palette_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_campaign_environment_lookup_fog_palette_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_environment_lookup_fog_palette;
using Access = logic::campaign_environment_lookup_fog_palette::Access;
using Outcome = logic::campaign_environment_lookup_fog_palette::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ENVIRONMENT_LOOKUP_FOG_PALETTE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_LOOKUP_FOG_PALETTE"); return v; }
enum Branch : unsigned { null_scenario, out_of_range, resolved_entry, branch_count };
static_assert(unsigned(Outcome::resolved_entry) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign environment lookup fog palette"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x1343b0u, 0x1343c0u, 0x1343c8u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::palette_data_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::scenario_ptr_r) this->gp[edx] = v;
        else if (a == Access::palette_data_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    bool clear_result_and_check_null(std::uint32_t scen) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->flags.logic(scen & scen, 4);
        return this->flags.zf;
    }
    bool index_is_negative() {
        this->flags.logic(this->gp[ecx] & this->gp[ecx], 4);
        return this->flags.sf != this->flags.of;
    }
    bool index_ge_count(std::uint32_t count) {
        this->flags.minus(this->gp[ecx], count, 4);
        return this->flags.sf == this->flags.of;
    }
    void compute_entry_ptr(std::uint32_t data) {
        this->gp[ecx] = this->flags.shift(this->gp[ecx], 4u, 4);
        this->gp[ecx] = this->flags.plus(this->gp[ecx], data, 4);
        this->gp[eax] = this->gp[ecx];
    }
    void finish() {
        this->ret(0x1343d5u, 0u);
        this->publish(0x1343d5u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::campaign_environment_lookup_fog_palette::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1343b0u, 0x1343d5u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_campaign_environment_lookup_fog_palette_detail
