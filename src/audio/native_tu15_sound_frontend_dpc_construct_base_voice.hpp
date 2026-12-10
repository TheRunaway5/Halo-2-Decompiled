#pragma once
// Boundary adapter for DirectSound MCPX base voice constructor, 38BF73
// (native_tu15_sound_frontend_dpc_construct_base_voice_systems.hpp).
// ABI: thiscall (ECX = voice, [ESP+4] = apu, [ESP+8] = settings) -> voice*, RET 8.
#include "audio/native_tu15_sound_frontend_dpc_construct_base_voice_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_construct_base_voice_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_construct_base_voice;
using Access = logic::sound_frontend_dpc_construct_base_voice::Access;
using Outcome = logic::sound_frontend_dpc_construct_base_voice::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_CONSTRUCT_BASE_VOICE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_CONSTRUCT_BASE_VOICE"); return v; }
enum Branch : unsigned { constructed, branch_count };
static_assert(unsigned(Outcome::constructed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC construct base voice"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38bf77u, 0x38bf7bu, 0x38bf82u, 0x38bf88u, 0x38bf88u, 0x38bf8cu, 0x38bf8cu, 0x38bf95u,
    0x38bf99u, 0x38bfa1u, 0x38bfa7u, 0x38bfaau, 0x38bfafu, 0x38bfb2u, 0x38bfb7u, 0x38bfbau,
    0x38bfbfu, 0x38bfc2u, 0x38bfc4u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::priority_w) + 1u);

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
        this->push(0x38bf73u, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
        this->push(0x38bf76u, this->gp[edi]);
        return this->gp[esi];
    }
    void push_arg(std::uint32_t pc, std::uint32_t v) { this->push(pc, v); }
    std::uint32_t clear32(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    std::uint32_t call_add_ref(std::uint32_t pc_call, std::uint32_t pc_ret) {
        this->call_routed(route, pc_call, pc_ret, logic::kAddRefNullableTarget);
        return this->gp[eax];
    }
    std::uint32_t set_eax(std::uint32_t v) { this->gp[eax] = v; return v; }
    void fill_invalid_voice_indices(std::uint32_t addr) {
        this->gp[edi] = addr;
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        const bool df = (this->s.other_flags & 1024u) != 0u;
        this->store(0x38bfceu, this->gp[edi], 4, this->gp[eax]);
        this->gp[edi] += df ? 4294967292u : 4u;
        this->store(0x38bfcfu, this->gp[edi], 2, this->gp[eax]);
        this->gp[edi] += df ? 4294967294u : 2u;
    }
    void finish(std::uint32_t voice) {
        this->gp[edi] = this->pop(0x38bfd1u);
        this->gp[eax] = voice;
        this->gp[esi] = this->pop(0x38bfd4u);
        this->ret(0x38bfd5u, 8u);
        this->publish(0x38bfd5u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_construct_base_voice::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38bf73u, 0x38bfd5u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_construct_base_voice_detail
