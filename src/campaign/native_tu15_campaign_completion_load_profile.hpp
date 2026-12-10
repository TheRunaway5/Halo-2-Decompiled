#pragma once
// Boundary adapter for campaign completion profile loader, 192A41
// (native_tu15_campaign_completion_load_profile_systems.hpp).
// ABI: eax=dest, ebx=out_handle_ptr, ecx=player_slot -> void, RET 0.
// HALO2_REFERENCE_CAMPAIGN_COMPLETION_LOAD_PROFILE=1 restores translated body.
// HALO2_VERIFY_CAMPAIGN_COMPLETION_LOAD_PROFILE=1 verifies against reference.
#include "campaign/native_tu15_campaign_completion_load_profile_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_campaign_completion_load_profile_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_completion_load_profile;
using Access = logic::campaign_completion_load_profile::Access;
using Outcome = logic::campaign_completion_load_profile::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_COMPLETION_LOAD_PROFILE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_COMPLETION_LOAD_PROFILE"); return v; }
enum Branch : unsigned { profile_loaded, profile_missing_or_unbound, branch_count };
static_assert(unsigned(Outcome::profile_missing_or_unbound) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign completion load profile"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x192a4du, 0x192a59u, 0x192a59u, 0x192a5bu, 0x192a62u, 0x192a6bu, 0x192a6du, 0x192a6du,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_handle_invalid_write) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t out_handle_ptr() const { return this->gp[ebx]; }
    bool df_set() const { return (this->s.other_flags & 0x400u) != 0u; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::profile_handle_read) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_and_dest() {
        this->push(0x192a41u, this->gp[edi]);
        this->gp[edi] = this->gp[eax];
        return this->gp[edi];
    }
    std::uint32_t call_lookup_profile() {
        this->call_routed(route, 0x192a44u, 0x192a49u, logic::kLookupProfileTarget);
        return this->gp[eax];
    }
    bool test_profile_ptr(std::uint32_t p) { this->flags.logic(p & p, 4); return !this->flags.zf; }
    bool test_profile_bound(std::uint8_t flags) { this->flags.logic(flags & 0x10u, 1); return !this->flags.zf; }
    void begin_copy(std::uint32_t profile, std::uint32_t &src) {
        this->push(0x192a52u, this->gp[esi]);
        this->push(0x192a53u, 0x78u);
        this->gp[ecx] = this->pop(0x192a55u);
        this->gp[esi] = profile + 0x18u;
        src = this->gp[esi];
    }
    void step_movsd(std::uint32_t &src, std::uint32_t &dst, std::uint32_t step4) {
        this->gp[esi] = src + step4;
        this->gp[edi] = dst + step4;
        --this->gp[ecx];
        src = this->gp[esi];
        dst = this->gp[edi];
    }
    void restore_esi() { this->gp[esi] = this->pop(0x192a61u); }
    void finish_loaded() {
        this->gp[edi] = this->pop(0x192a64u);
        this->ret(0x192a65u, 0u);
        this->publish(0x192a65u);
    }
    void begin_zero() {
        this->push(0x192a66u, 0x78u);
        this->gp[ecx] = this->pop(0x192a68u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }
    void step_stosd(std::uint32_t &dst, std::uint32_t step4) {
        this->gp[edi] = dst + step4;
        --this->gp[ecx];
        dst = this->gp[edi];
    }
    std::uint32_t or_neg1(std::uint32_t cur) {
        return this->flags.logic(cur | 0xffffffffu, 4);
    }
    void finish_empty() {
        this->gp[edi] = this->pop(0x192a70u);
        this->ret(0x192a71u, 0u);
        this->publish(0x192a71u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::campaign_completion_load_profile::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x192a41u, 0x192a71u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_campaign_completion_load_profile_detail
