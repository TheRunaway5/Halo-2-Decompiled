#pragma once
// Boundary adapter for sampling a random unit direction vector from the lookup table, 148DE0.
#include "rendering/effects/native_tu15_effect_particle_frame_sample_unit_direction_table_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_effect_particle_frame_sample_unit_direction_table_detail {
using native_object_tick_detail::Trace;
using native_object_tick_detail::sx16;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_sample_unit_direction_table;
using Access = logic::effect_particle_frame_sample_unit_direction_table::Access;
using Outcome = logic::effect_particle_frame_sample_unit_direction_table::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_SAMPLE_UNIT_DIRECTION_TABLE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_SAMPLE_UNIT_DIRECTION_TABLE"); return v; }
enum Branch : unsigned { sampled, branch_count };
static_assert(unsigned(Outcome::sampled) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame sample_unit_direction_table"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x148de0u, 0x148deeu, 0x148e0au, 0x148e0eu, 0x148e10u, 0x148e13u, 0x148e16u, 0x148e19u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_z_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::rng_seed_r: this->gp[ecx] = v; break;
        case Access::table_x_r:
        case Access::table_y_r: this->gp[esi] = v; break;
        case Access::table_z_r: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    std::uint32_t seed_ptr() const { return this->gp[edx]; }
    std::uint32_t advance_lcg(std::uint32_t seed) {
        this->gp[ecx] = this->flags.product(seed, logic::kLcgMultiplier);
        this->gp[ecx] = this->flags.plus(this->gp[ecx], logic::kLcgIncrement, 4);
        return this->gp[ecx];
    }
    std::uint32_t compute_entry_ptr(std::uint32_t next_seed) {
        this->gp[ecx] = this->flags.right(next_seed, 16u, 4, false);
        this->gp[ecx] = this->flags.product(this->gp[ecx], logic::kDirectionTableCount);
        this->gp[ecx] = this->flags.right(this->gp[ecx], 16u, 4, false);
        this->gp[ecx] = sx16(this->gp[ecx]);
        this->gp[ecx] = this->gp[ecx] + this->gp[ecx] * 2u;
        this->gp[edx] = logic::kDirectionTableAddr + this->gp[ecx] * 4u;
        return this->gp[edx];
    }
    void begin_copy() { this->push(0x148e09u, this->gp[esi]); }
    std::uint32_t select_out_ptr() {
        this->gp[ecx] = this->gp[eax];
        return this->gp[ecx];
    }
    void finish() {
        this->gp[esi] = this->pop(0x148e1cu);
        this->ret(0x148e1du, 0u);
        this->publish(0x148e1du);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_sample_unit_direction_table::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x148de0u, 0x148e1du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_effect_particle_frame_sample_unit_direction_table_detail
