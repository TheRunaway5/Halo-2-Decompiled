#pragma once
// Boundary adapter for profile binding slot value setter, 54FB0
// (native_tu15_profile_binding_set_slot_value_systems.hpp).
// ABI: ecx=slot_index, stack (value) -> void, RET 4.
// HALO2_REFERENCE_PROFILE_BINDING_SET_SLOT_VALUE=1 restores the translated body.
// HALO2_VERIFY_PROFILE_BINDING_SET_SLOT_VALUE=1 records and replays against reference.
#include "input/native_tu15_profile_binding_set_slot_value_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "input/native_tu15_profile_binding_port.hpp"

namespace halo2::native_profile_binding_set_slot_value_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_profile_binding_set_slot_value;
using Access = logic::profile_binding_set_slot_value::Access;
using Outcome = logic::profile_binding_set_slot_value::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PROFILE_BINDING_SET_SLOT_VALUE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PROFILE_BINDING_SET_SLOT_VALUE"); return v; }
enum Branch : unsigned { global_disabled, device_disabled, stored_slot_value, branch_count };
static_assert(unsigned(Outcome::stored_slot_value) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Profile binding set slot value"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x54fb0u, 0x54fb9u, 0x54fc2u, 0x54fc6u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot_value_write) + 1u);

template<class State, bool PublishInstructions = false>
struct Adapter : native_profile_binding_detail::Port<State, PublishInstructions> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : native_profile_binding_detail::Port<State, PublishInstructions>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }

    bool is_nonzero8(std::uint8_t v, std::uint32_t site) {
        this->at(site);
        this->flags.logic(std::uint32_t(v) & std::uint32_t(v), 1);
        this->at(site + 2);
        return !this->flags.zf;
    }
    void finish(std::uint32_t pop_bytes) {
        this->ret(0x54fcdu, pop_bytes);
        this->publish(0x54fcdu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == global_flag_read || a == device_flag_read) {
            this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu);
        } else if (a == arg_value_read) {
            this->gp[eax] = v;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::profile_binding_set_slot_value::run(memory, *this);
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
    return run_owner(s, 0x54fb0u, 0x54fcdu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>(v, c, t);
        });
}
} // namespace halo2::native_profile_binding_set_slot_value_detail
