#pragma once
// Boundary adapter for input device binding activity predicate, 149E96
// (native_tu15_input_device_binding_active_systems.hpp).
// ABI: EAX = binding_ptr -> EAX = 0 or 1, RET 0.
// HALO2_REFERENCE_INPUT_DEVICE_BINDING_ACTIVE=1 restores the translated body.
// HALO2_VERIFY_INPUT_DEVICE_BINDING_ACTIVE=1 records the native run and replays
// the unmodified translated body against it.
#include "input/native_tu15_input_device_binding_active_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_input_device_binding_active_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_input_device_binding_active;
using Access = logic::input_device_binding_active::Access;
using Outcome = logic::input_device_binding_active::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_INPUT_DEVICE_BINDING_ACTIVE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_INPUT_DEVICE_BINDING_ACTIVE"); return v; }
enum Branch : unsigned {
    inactive,
    primary_active,
    secondary_active,
    branch_count,
};
static_assert(unsigned(Outcome::secondary_active) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Input device binding active"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x149e96u, // primary_handle_read
    0x149e9cu, // secondary_handle_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::secondary_handle_read) + 1u);

template<class State, bool PublishInstructions = false>
struct Adapter : Port<State, PublishInstructions> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State, PublishInstructions>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t eax_val() const { return this->gp[eax]; }
    bool is_nonzero(std::uint32_t v, std::uint32_t branch) {
        this->flags.minus(v, 0u, 4);
        this->at(branch);
        return !this->flags.zf;
    }
    void finish_inactive() {
        this->at(0x149ea2u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->ret(0x149ea4u, 0u);
        this->publish(0x149ea4u);
    }
    void finish_active() {
        this->at(0x149ea5u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(0x149ea7u);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        this->ret(0x149ea8u, 0u);
        this->publish(0x149ea8u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::input_device_binding_active::run(memory, *this);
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
    return run_owner(s, 0x149e96u, 0x149ea8u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_input_device_binding_active_detail
