#pragma once
// Boundary adapter for profile binding slot update applier, 55E30
// (native_tu15_profile_binding_apply_slot_update_systems.hpp).
// ABI: eax=slot, ebx=device*, esi=preset* -> void, RET 0. Direct child: 33CE8D.
// HALO2_REFERENCE_PROFILE_BINDING_APPLY_SLOT_UPDATE=1 restores the translated body.
// HALO2_VERIFY_PROFILE_BINDING_APPLY_SLOT_UPDATE=1 records and replays against reference.
#include "input/native_tu15_profile_binding_apply_slot_update_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "input/native_tu15_profile_binding_port.hpp"

namespace halo2::native_profile_binding_apply_slot_update_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_profile_binding_apply_slot_update;
using Access = logic::profile_binding_apply_slot_update::Access;
using Outcome = logic::profile_binding_apply_slot_update::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PROFILE_BINDING_APPLY_SLOT_UPDATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PROFILE_BINDING_APPLY_SLOT_UPDATE"); return v; }
enum Branch : unsigned { inactive, invoke_failed, copied_state, branch_count };
static_assert(unsigned(Outcome::copied_state) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Profile binding apply slot update"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x55e33u, 0x55e3au, 0x55e49u, 0x55e52u, 0x55e54u,
    0x55e57u, 0x55e5au, 0x55e5du, 0x55e60u, 0x55e63u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot_w3_write) + 1u);

template<class State, class InvokeThunkChild, bool PublishInstructions = false>
struct Adapter : native_profile_binding_detail::Port<State, PublishInstructions> {
    InvokeThunkChild &invoke_thunk_child;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, InvokeThunkChild &ic)
        : native_profile_binding_detail::Port<State, PublishInstructions>(s, c, t, {}), invoke_thunk_child(ic) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t ebx_val() const { return this->gp[ebx]; }
    std::uint32_t esi_val() const { return this->gp[esi]; }

    std::uint32_t push_edi_and_save_slot() {
        this->push(0x55e30u, this->gp[edi]);
        this->at(0x55e31u);
        this->gp[edi] = this->gp[eax];
        return this->gp[edi];
    }
    bool is_nonzero8(std::uint8_t v) {
        this->at(0x55e36u);
        this->flags.logic(std::uint32_t(v) & std::uint32_t(v), 1);
        this->at(0x55e38u);
        return !this->flags.zf;
    }
    std::uint32_t call_invoke(std::uint32_t preset, std::uint32_t slot, std::uint32_t host, std::uint32_t target) {
        this->push(0x55e3du, preset);
        this->push(0x55e3eu, slot);
        this->push(0x55e3fu, host);
        this->call(0x55e40u, 0x55e45u, target, invoke_thunk_child);
        return this->gp[eax];
    }
    bool is_negative32(std::uint32_t v) {
        this->at(0x55e45u);
        this->flags.logic(v & v, 4);
        this->at(0x55e47u);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t compute_slot_dest(std::uint32_t slots_base, std::uint32_t slot) {
        this->at(0x55e4bu);
        this->gp[edi] = this->flags.shift(slot, 4u, 4);
        this->at(0x55e4eu);
        this->gp[eax] = slots_base + this->gp[edi];
        return this->gp[eax];
    }
    void finish() {
        this->gp[edi] = this->pop(0x55e66u);
        this->ret(0x55e67u, 0u);
        this->publish(0x55e67u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case device_active_read: this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        case device_host_read: this->gp[eax] = v; break;
        case preset_w0_read:
        case preset_w2_read: this->gp[ecx] = v; break;
        case preset_w1_read:
        case preset_w3_read: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::profile_binding_apply_slot_update::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class InvokeThunkChild>
void run_native(State &s, InvokeThunkChild invoke_thunk_child) {
    Adapter<State, InvokeThunkChild, true> owner(s, nullptr, nullptr, invoke_thunk_child);
    owner.run();
}

template<class State, class Reference, class InvokeThunkChild>
bool bridge(State &s, Reference reference, InvokeThunkChild invoke_thunk_child) {
    return run_owner(s, 0x55e30u, 0x55e67u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, InvokeThunkChild>(v, c, t, invoke_thunk_child);
        });
}
} // namespace halo2::native_profile_binding_apply_slot_update_detail
