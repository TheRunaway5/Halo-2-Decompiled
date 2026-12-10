#pragma once
// Boundary adapter for DirectSound MCPX APU core constructor, 38871C
// (native_tu15_sound_sdk_construct_apu_core_systems.hpp).
// ABI: thiscall (ECX = apu, [ESP+4] = settings) -> apu*, RET 4.
#include "audio/native_tu15_sound_sdk_construct_apu_core_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_construct_apu_core_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_construct_apu_core;
using Access = logic::sound_sdk_construct_apu_core::Access;
using Outcome = logic::sound_sdk_construct_apu_core::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_CONSTRUCT_APU_CORE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_CONSTRUCT_APU_CORE"); return v; }
enum Branch : unsigned { constructed, branch_count };
static_assert(unsigned(Outcome::constructed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK construct APU core"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x388720u, 0x388729u, 0x38872fu, 0x38873eu, 0x388744u, 0x38874au, 0x388751u,
    0x388766u, 0x388769u, 0x388777u, 0x38877du, 0x388785u, 0x38878bu, 0x388793u,
    0x388799u, 0x38879bu, 0x38879eu, 0x3887a4u, 0x3887a7u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::free_3d_val_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::free_2d_ptr_r || a == Access::free_3d_ptr_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog() {
        this->push(0x38871cu, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
        this->push(0x38871fu, this->gp[edi]);
        return this->gp[esi];
    }
    std::uint32_t prepare_base_ctor(std::uint32_t apu, std::uint32_t settings) {
        this->push(0x388720u, settings);
        this->gp[edi] = apu + 8u;
        this->gp[ecx] = this->gp[edi];
        return this->gp[edi];
    }
    void call_base_ctor() {
        this->call_routed(route, 0x388736u, 0x38873bu, logic::kConstructApuBaseTarget);
    }
    void set_mapping_pool_this(std::uint32_t addr) { this->gp[ecx] = addr; }
    void call_mapping_pool_ctor() {
        this->call_routed(route, 0x388758u, 0x38875du, logic::kConstructMappingPoolTarget);
    }
    std::uint32_t init_active_heads_loop(std::uint32_t apu) {
        this->push(0x38875du, 3u);
        this->gp[eax] = apu + 0x488u;
        this->gp[ecx] = this->pop(0x388765u);
        return this->gp[eax];
    }
    bool step_active_heads_loop(std::uint32_t &head) {
        this->gp[eax] = this->flags.plus(this->gp[eax], 8u, 4);
        head = this->gp[eax];
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, true);
        return !this->flags.zf;
    }
    std::uint32_t set_eax(std::uint32_t v) { this->gp[eax] = v; return v; }
    void finish(std::uint32_t apu) {
        this->gp[edi] = this->pop(0x3887adu);
        this->gp[eax] = apu;
        this->gp[esi] = this->pop(0x3887b0u);
        this->ret(0x3887b1u, 4u);
        this->publish(0x3887b1u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_construct_apu_core::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38871cu, 0x3887b1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_sdk_construct_apu_core_detail
