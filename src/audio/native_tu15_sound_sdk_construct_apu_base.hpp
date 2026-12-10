#pragma once
// Boundary adapter for DirectSound MCPX APU hardware base constructor, 38E801
// (native_tu15_sound_sdk_construct_apu_base_systems.hpp).
// ABI: thiscall (ECX = apu_base, [ESP+4] = settings) -> apu_base*, RET 4.
#include "audio/native_tu15_sound_sdk_construct_apu_base_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_construct_apu_base_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_construct_apu_base;
using Access = logic::sound_sdk_construct_apu_base::Access;
using Outcome = logic::sound_sdk_construct_apu_base::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_CONSTRUCT_APU_BASE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_CONSTRUCT_APU_BASE"); return v; }
enum Branch : unsigned { constructed, branch_count };
static_assert(unsigned(Outcome::constructed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK construct APU base"}; return v; }

inline constexpr std::uint32_t sites[]{0x38e807u, 0x38e812u, 0x38e81bu};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::settings_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog() {
        this->push(0x38e801u, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
        this->gp[ecx] = this->gp[esi] + 0x14u;
        return this->gp[esi];
    }
    void call_bind_ac97() {
        this->call_routed(route, 0x38e80du, 0x38e812u, logic::kBindAc97Target);
    }
    std::uint32_t call_add_ref(std::uint32_t sarg) {
        this->push(0x38e812u, sarg);
        this->call_routed(route, 0x38e816u, 0x38e81bu, logic::kAddRefNullableTarget);
        return this->gp[eax];
    }
    void finish(std::uint32_t base) {
        this->gp[eax] = base;
        this->gp[esi] = this->pop(0x38e820u);
        this->ret(0x38e821u, 4u);
        this->publish(0x38e821u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_construct_apu_base::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38e801u, 0x38e821u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_sdk_construct_apu_base_detail
