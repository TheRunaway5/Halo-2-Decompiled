#pragma once
// Boundary adapter for CTF activation constant-true predicate, A6780
// (native_tu15_ctf_activation_always_true_systems.hpp).
// ABI: void -> al=1 (upper 24 bits of eax preserved), RET 0.
// HALO2_REFERENCE_CTF_ACTIVATION_ALWAYS_TRUE=1 restores translated body.
// HALO2_VERIFY_CTF_ACTIVATION_ALWAYS_TRUE=1 verifies against reference.
#include "gameplay/multiplayer/native_tu15_ctf_activation_always_true_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ctf_activation_always_true_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_activation_always_true;
using Outcome = logic::ctf_activation_always_true::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_ACTIVATION_ALWAYS_TRUE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_ACTIVATION_ALWAYS_TRUE"); return v; }
enum Branch : unsigned { returned_true, branch_count };
static_assert(unsigned(Outcome::returned_true) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF activation always true"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    void set_result_byte(std::uint8_t value) {
        this->at(0xa6780u);
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | std::uint32_t(value);
    }
    void finish() {
        this->ret(0xa6782u, 0u);
        this->publish(0xa6782u);
    }

    void run() {
        const auto outcome = logic::ctf_activation_always_true::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0xa6780u, 0xa6782u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ctf_activation_always_true_detail
