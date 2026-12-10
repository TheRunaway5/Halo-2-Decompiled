#pragma once
// Boundary adapter for CTF spawn descriptor initialization, 1A87C0
// (native_tu15_ctf_activation_init_spawn_descriptor_systems.hpp).
// ABI: eax=desc_ptr, ecx=primary_tag, edx=variant_id -> void (ecx=-1), leaf, RET 0.
// HALO2_REFERENCE_CTF_ACTIVATION_INIT_SPAWN_DESCRIPTOR=1 restores translated body.
// HALO2_VERIFY_CTF_ACTIVATION_INIT_SPAWN_DESCRIPTOR=1 verifies against reference.
#include "gameplay/multiplayer/native_tu15_ctf_activation_init_spawn_descriptor_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ctf_activation_init_spawn_descriptor_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_activation_init_spawn_descriptor;
using Access = logic::ctf_activation_init_spawn_descriptor::Access;
using Outcome = logic::ctf_activation_init_spawn_descriptor::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_ACTIVATION_INIT_SPAWN_DESCRIPTOR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_ACTIVATION_INIT_SPAWN_DESCRIPTOR"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF activation init spawn descriptor"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1a87c0u, 0x1a87c5u, 0x1a87c8u, 0x1a87cbu, 0x1a87ceu,
    0x1a87d1u, 0x1a87d4u, 0x1a87d7u, 0x1a87deu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::placement_index_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t set_ecx_invalid() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | logic::kInvalidDatum, 4);
        return this->gp[ecx];
    }
    void finish() {
        this->ret(0x1a87e2u, 0u);
        this->publish(0x1a87e2u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ctf_activation_init_spawn_descriptor::run(
            memory, *this, this->gp[eax], this->gp[ecx], this->gp[edx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1a87c0u, 0x1a87e2u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ctf_activation_init_spawn_descriptor_detail
