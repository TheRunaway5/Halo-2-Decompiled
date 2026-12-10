#pragma once
// Boundary adapter for CTF objective object registration, 160A90
// (native_tu15_ctf_activation_register_objective_object_systems.hpp).
// ABI: stdcall(object_datum, slot_type) -> void, dispatches B7E50/vtable+0x54/160C90, RET 8.
// HALO2_REFERENCE_CTF_ACTIVATION_REGISTER_OBJECTIVE_OBJECT=1 restores translated body.
// HALO2_VERIFY_CTF_ACTIVATION_REGISTER_OBJECTIVE_OBJECT=1 verifies against reference.
#include "gameplay/multiplayer/native_tu15_ctf_activation_register_objective_object_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ctf_activation_register_objective_object_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_activation_register_objective_object;
using Access = logic::ctf_activation_register_objective_object::Access;
using Outcome = logic::ctf_activation_register_objective_object::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_ACTIVATION_REGISTER_OBJECTIVE_OBJECT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_ACTIVATION_REGISTER_OBJECTIVE_OBJECT"); return v; }
enum Branch : unsigned { no_active_engine, table_full, registered, branch_count };
static_assert(unsigned(Outcome::registered) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF activation register objective object"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x160a91u, 0x160a97u, 0x160a9du, 0x160aa7u, 0x160ab1u, 0x160ac1u,
    0x160ac8u, 0x160accu, 0x160adfu, 0x160ae5u, 0x160ae5u, 0x160af6u,
    0x160afbu, 0x160b02u, 0x160b05u, 0x160b09u, 0x160b1fu, 0x160b24u,
    0x160b2du, 0x160b2fu, 0x160b32u, 0x160b35u, 0x160b3bu, 0x160b42u,
    0x160b45u, 0x160b48u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::holder_datum_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::globals_r: this->gp[ebx] = v; break;
        case Access::etype_r0:
        case Access::objects_base_r0:
        case Access::tracked_count_r:
        case Access::sound_datum_r:
            this->gp[eax] = v; break;
        case Access::arg_type_r0:
        case Access::arg_type_r1:
            this->gp[eax] = (this->gp[eax] & 0xffff0000u) | (v & 0xffffu); break;
        case Access::engine_r0:
        case Access::object_ptr_r1:
        case Access::etype_r1:
        case Access::engine_r1:
            this->gp[ecx] = v; break;
        case Access::objects_array_r:
        case Access::objects_base_r1:
        case Access::vtable_r:
            this->gp[edx] = v; break;
        case Access::arg_datum_r: this->gp[ebp] = v; break;
        case Access::object_ptr_r0:
        case Access::holder_datum_r:
            this->gp[esi] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void push_ebx() { this->push(0x160a90u, this->gp[ebx]); }
    bool test_engine_and_push_ebp(std::uint32_t engine) {
        this->flags.logic(engine & engine, 4);
        this->push(0x160aa6u, this->gp[ebp]);
        return !this->flags.zf;
    }
    std::uint32_t scale_object_slot_step1(std::uint32_t datum) {
        const std::uint32_t idx = this->flags.logic(datum & 0xffffu, 4);
        this->gp[eax] = idx;
        this->gp[ecx] = idx + idx * 2u;
        return this->gp[ecx];
    }
    std::uint32_t scale_object_slot_step2_push_esi(std::uint32_t slot3) {
        this->gp[ecx] = this->flags.shift(slot3, 2u, 4);
        this->push(0x160ac7u, this->gp[esi]);
        return this->gp[ecx];
    }
    bool below_eight(std::uint32_t count) {
        this->flags.minus(count, logic::kMaxTrackedObjects, 4);
        return this->flags.cf;
    }
    std::uint32_t push_edi_and_inc_count(std::uint32_t count) {
        this->push(0x160adbu, this->gp[edi]);
        this->gp[edi] = count + 1u;
        return this->gp[edi];
    }
    std::uint8_t or_flag40(std::uint8_t f) {
        return std::uint8_t(this->flags.logic(f | 0x40u, 1));
    }
    std::uint32_t compute_entry_ptr(std::uint32_t eg, std::uint32_t count) {
        this->gp[eax] = this->flags.shift(count, 4u, 4);
        this->gp[edi] = 0xc1cu + this->gp[eax] + eg;
        return this->gp[edi];
    }
    bool is_invalid(std::uint32_t d) {
        this->flags.minus(d, logic::kInvalidDatum, 4);
        return this->flags.zf;
    }
    void call_notify_sound(std::uint32_t snd) {
        this->push(0x160b14u, 0x1000u);
        this->push(0x160b19u, snd);
        this->call_routed(route, 0x160b1au, 0x160b1fu, logic::kNotifySoundTarget);
    }
    void set_eax_invalid() { this->gp[eax] = logic::kInvalidDatum; }
    void push_obj_datum(std::uint32_t d) { this->push(0x160b44u, d); }
    void call_vtable_register(std::uint32_t fn) {
        this->call_routed(route, 0x160b45u, 0x160b48u, fn);
    }
    bool is_invalid_and_pop_edi(std::uint32_t holder) {
        this->flags.minus(holder, logic::kInvalidDatum, 4);
        this->gp[edi] = this->pop(0x160b51u);
        return this->flags.zf;
    }
    void call_attach_holder(std::uint32_t obj_datum, std::uint32_t holder) {
        this->push(0x160b54u, holder);
        this->push(0x160b55u, obj_datum);
        this->call_routed(route, 0x160b56u, 0x160b5bu, logic::kAttachHolderTarget);
    }
    void finish_no_esi() {
        this->gp[ebp] = this->pop(0x160b5cu);
        this->gp[ebx] = this->pop(0x160b5du);
        this->ret(0x160b5eu, 8u);
        this->publish(0x160b5eu);
    }
    void finish_pop_esi() {
        this->gp[esi] = this->pop(0x160b5bu);
        finish_no_esi();
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ctf_activation_register_objective_object::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x160a90u, 0x160b5eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ctf_activation_register_objective_object_detail
