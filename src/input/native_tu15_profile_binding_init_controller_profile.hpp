#pragma once
// Boundary adapter for controller profile block initializer, 156320
// (native_tu15_profile_binding_init_controller_profile_systems.hpp).
// ABI: edx=profile* -> void, RET 0.
// HALO2_REFERENCE_PROFILE_BINDING_INIT_CONTROLLER_PROFILE=1 restores the translated body.
// HALO2_VERIFY_PROFILE_BINDING_INIT_CONTROLLER_PROFILE=1 records and replays against reference.
#include "input/native_tu15_profile_binding_init_controller_profile_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "input/native_tu15_profile_binding_port.hpp"

namespace halo2::native_profile_binding_init_controller_profile_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_profile_binding_init_controller_profile;
using Access = logic::profile_binding_init_controller_profile::Access;
using Outcome = logic::profile_binding_init_controller_profile::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PROFILE_BINDING_INIT_CONTROLLER_PROFILE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PROFILE_BINDING_INIT_CONTROLLER_PROFILE"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Profile binding init controller profile"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x15632au, 0x15632fu, 0x156331u, 0x156334u, 0x156337u,
    0x15633du, 0x15633fu, 0x156342u, 0x15634au, 0x15634du,
    0x156350u, 0x156353u, 0x156359u, 0x15635fu, 0x156366u,
    0x15636du,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::flag_7d_write) + 1u);

template<class State, bool PublishInstructions = false>
struct Adapter : native_profile_binding_detail::Port<State, PublishInstructions> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : native_profile_binding_detail::Port<State, PublishInstructions>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t edx_val() const { return this->gp[edx]; }
    bool df_set() const { return (this->s.other_flags & 0x400u) != 0u; }

    std::uint32_t setup_stosd(std::uint32_t dst, std::uint32_t dwords) {
        this->at(0x156320u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->push(0x156322u, this->gp[edi]);
        this->at(0x156323u);
        this->gp[ecx] = dwords;
        this->at(0x156328u);
        this->gp[edi] = dst;
        return this->gp[edi];
    }
    std::uint32_t step_stosd(std::uint32_t dst, std::uint32_t step) {
        this->gp[edi] = dst + step;
        --this->gp[ecx];
        return this->gp[edi];
    }
    std::uint32_t set_ecx(std::uint32_t v, std::uint32_t site) {
        this->at(site);
        this->gp[ecx] = v;
        return this->gp[ecx];
    }
    void set_neg1_eax_and_zero_cl() {
        this->at(0x156345u);
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        this->at(0x156348u);
        const std::uint32_t cl = this->flags.logic((this->gp[ecx] ^ this->gp[ecx]) & 0xffu, 1);
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (cl & 0xffu);
    }
    void finish() {
        this->gp[edi] = this->pop(0x156370u);
        this->ret(0x156371u, 0u);
        this->publish(0x156371u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::profile_binding_init_controller_profile::run(memory, *this);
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
    return run_owner(s, 0x156320u, 0x156371u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>(v, c, t);
        });
}
} // namespace halo2::native_profile_binding_init_controller_profile_detail
