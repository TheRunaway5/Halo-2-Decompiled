#pragma once
// Boundary adapter for CTF unit tag team lookup from datum, 106350
// (native_tu15_ctf_activation_unit_team_from_datum_systems.hpp).
// ABI: eax=unit_datum -> ax=default_team (upper 16 bits of eax preserved), RET 0.
// HALO2_REFERENCE_CTF_ACTIVATION_UNIT_TEAM_FROM_DATUM=1 restores translated body.
// HALO2_VERIFY_CTF_ACTIVATION_UNIT_TEAM_FROM_DATUM=1 verifies against reference.
#include "gameplay/multiplayer/native_tu15_ctf_activation_unit_team_from_datum_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ctf_activation_unit_team_from_datum_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_activation_unit_team_from_datum;
using Access = logic::ctf_activation_unit_team_from_datum::Access;
using Outcome = logic::ctf_activation_unit_team_from_datum::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_ACTIVATION_UNIT_TEAM_FROM_DATUM"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_ACTIVATION_UNIT_TEAM_FROM_DATUM"); return v; }
enum Branch : unsigned { resolved, branch_count };
static_assert(unsigned(Outcome::resolved) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF activation unit team from datum"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x106350u, 0x106356u, 0x106361u, 0x106365u, 0x106367u, 0x106376u, 0x10637au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::unit_default_team_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::objects_array_r || a == Access::object_tag_datum_r) this->gp[ecx] = v;
        else if (a == Access::objects_base_r || a == Access::tag_instances_r) this->gp[edx] = v;
        else if (a == Access::object_ptr_r || a == Access::tag_data_ptr_r) this->gp[eax] = v;
        else this->gp[eax] = (this->gp[eax] & 0xffff0000u) | (v & 0xffffu);
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t scale_object_slot(std::uint32_t datum) {
        const std::uint32_t idx = this->flags.logic(datum & 0xffffu, 4);
        this->gp[eax] = idx + idx * 2u;
        return this->gp[eax];
    }
    std::uint32_t scale_tag_slot(std::uint32_t tag_datum) {
        std::uint32_t idx = this->flags.logic(tag_datum & 0xffffu, 4);
        idx = this->flags.shift(idx, 4u, 4);
        this->gp[ecx] = idx;
        return idx;
    }
    void finish() {
        this->ret(0x106381u, 0u);
        this->publish(0x106381u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ctf_activation_unit_team_from_datum::run(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x106350u, 0x106381u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ctf_activation_unit_team_from_datum_detail
