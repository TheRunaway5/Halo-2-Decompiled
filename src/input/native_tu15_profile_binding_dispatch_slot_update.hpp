#pragma once
// Boundary adapter for profile binding slot update dispatcher, 53840
// (native_tu15_profile_binding_dispatch_slot_update_systems.hpp).
// ABI: ecx=preset_idx, stack (slot) -> void, RET 4. Direct child: 55E30.
// HALO2_REFERENCE_PROFILE_BINDING_DISPATCH_SLOT_UPDATE=1 restores the translated body.
// HALO2_VERIFY_PROFILE_BINDING_DISPATCH_SLOT_UPDATE=1 records and replays against reference.
#include "input/native_tu15_profile_binding_dispatch_slot_update_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "input/native_tu15_profile_binding_port.hpp"

namespace halo2::native_profile_binding_dispatch_slot_update_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_profile_binding_dispatch_slot_update;
using Access = logic::profile_binding_dispatch_slot_update::Access;
using Outcome = logic::profile_binding_dispatch_slot_update::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PROFILE_BINDING_DISPATCH_SLOT_UPDATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PROFILE_BINDING_DISPATCH_SLOT_UPDATE"); return v; }
enum Branch : unsigned { global_disabled, device_disabled, dispatched_update, branch_count };
static_assert(unsigned(Outcome::dispatched_update) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Profile binding dispatch slot update"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x53840u, 0x53849u, 0x53852u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_slot_read) + 1u);

template<class State, class ApplyChild, bool PublishInstructions = false>
struct Adapter : native_profile_binding_detail::Port<State, PublishInstructions> {
    ApplyChild &apply_child;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, ApplyChild &ac)
        : native_profile_binding_detail::Port<State, PublishInstructions>(s, c, t, {}), apply_child(ac) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }

    bool is_nonzero8(std::uint8_t v, std::uint32_t site) {
        this->at(site);
        this->flags.logic(std::uint32_t(v) & std::uint32_t(v), 1);
        this->at(site + 2);
        return !this->flags.zf;
    }
    void call_apply_update(std::uint32_t, std::uint32_t preset_base, std::uint32_t dev_block, std::uint32_t target) {
        this->push(0x53856u, this->gp[ebx]);
        this->push(0x53857u, this->gp[esi]);
        this->at(0x53858u);
        this->gp[esi] = this->gp[ecx];
        this->at(0x5385au);
        this->gp[esi] = this->flags.shift(this->gp[esi], 4u, 4);
        this->at(0x5385du);
        this->gp[esi] = this->flags.plus(this->gp[esi], preset_base, 4);
        this->at(0x53863u);
        this->gp[ebx] = dev_block;
        this->call(0x53868u, 0x5386du, target, apply_child);
        this->gp[esi] = this->pop(0x5386du);
        this->gp[ebx] = this->pop(0x5386eu);
    }
    void finish(std::uint32_t pop_bytes) {
        this->ret(0x5386fu, pop_bytes);
        this->publish(0x5386fu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == global_flag_read || a == device_flag_read) {
            this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu);
        } else if (a == arg_slot_read) {
            this->gp[eax] = v;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::profile_binding_dispatch_slot_update::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class ApplyChild>
void run_native(State &s, ApplyChild apply_child) {
    Adapter<State, ApplyChild, true> owner(s, nullptr, nullptr, apply_child);
    owner.run();
}

template<class State, class Reference, class ApplyChild>
bool bridge(State &s, Reference reference, ApplyChild apply_child) {
    return run_owner(s, 0x53840u, 0x5386fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, ApplyChild>(v, c, t, apply_child);
        });
}
} // namespace halo2::native_profile_binding_dispatch_slot_update_detail
