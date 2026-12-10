#pragma once
// Boundary adapter for profile binding user rank query, 192B91
// (native_tu15_profile_binding_query_user_rank_systems.hpp).
// ABI: eax=user_index -> eax=rank_or_4, RET 0.
// HALO2_REFERENCE_PROFILE_BINDING_QUERY_USER_RANK=1 restores the translated body.
// HALO2_VERIFY_PROFILE_BINDING_QUERY_USER_RANK=1 records and replays against reference.
#include "input/native_tu15_profile_binding_query_user_rank_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "input/native_tu15_profile_binding_port.hpp"

namespace halo2::native_profile_binding_query_user_rank_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_profile_binding_query_user_rank;
using Access = logic::profile_binding_query_user_rank::Access;
using Outcome = logic::profile_binding_query_user_rank::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PROFILE_BINDING_QUERY_USER_RANK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PROFILE_BINDING_QUERY_USER_RANK"); return v; }
enum Branch : unsigned { returned_profile_value, override_returned_four, branch_count };
static_assert(unsigned(Outcome::override_returned_four) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Profile binding query user rank"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x192b97u, 0x192b9eu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::profile_rank_read) + 1u);

template<class State, bool PublishInstructions = false>
struct Adapter : native_profile_binding_detail::Port<State, PublishInstructions> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : native_profile_binding_detail::Port<State, PublishInstructions>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t eax_val() const { return this->gp[eax]; }

    std::uint32_t mul_stride(std::uint32_t idx, std::uint32_t stride) {
        this->at(0x192b91u);
        this->gp[eax] = this->flags.product(idx, stride);
        return this->gp[eax];
    }
    bool is_nonzero_cmp0_byte(std::uint8_t v) {
        this->flags.minus(std::uint32_t(v), 0u, 1);
        return !this->flags.zf;
    }
    void push_pop_four() {
        this->push(0x192ba6u, 4u);
        this->gp[eax] = this->pop(0x192ba8u);
    }
    void finish() {
        this->ret(0x192ba9u, 0u);
        this->publish(0x192ba9u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::profile_rank_read) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::profile_binding_query_user_rank::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State>
void run_native(State &s) {
    Adapter<State, true> owner(s, nullptr, nullptr);
    owner.run();
}

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x192b91u, 0x192ba9u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>(v, c, t);
        });
}
} // namespace halo2::native_profile_binding_query_user_rank_detail
