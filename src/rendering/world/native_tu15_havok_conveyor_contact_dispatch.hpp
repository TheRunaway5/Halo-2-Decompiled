#pragma once
// Boundary adapter for Havok conveyor contact listener dispatch, 1E1170
// (native_tu15_havok_conveyor_contact_dispatch_systems.hpp).
// ABI: ESI = listener_ptr, [ESP+4] = arg0, [ESP+8] = arg1 -> RET 8.
// HALO2_REFERENCE_HAVOK_CONVEYOR_CONTACT_DISPATCH=1 restores the translated body.
// HALO2_VERIFY_HAVOK_CONVEYOR_CONTACT_DISPATCH=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/world/native_tu15_havok_conveyor_contact_dispatch_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_havok_conveyor_contact_dispatch_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_conveyor_contact_dispatch;
using Access = logic::havok_conveyor_contact_dispatch::Access;
using Outcome = logic::havok_conveyor_contact_dispatch::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_CONVEYOR_CONTACT_DISPATCH"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_CONVEYOR_CONTACT_DISPATCH"); return v; }
enum Branch : unsigned { flag_nonzero, flag_zero_null_owner, flag_zero_refreshed, branch_count };
static_assert(unsigned(Outcome::flag_zero_refreshed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok conveyor contact dispatch"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1e117du, // flag_byte_read
    0x1e1182u, // owner_ptr_read
    0x1e1190u, // arg1_read
    0x1e1194u, // delegate_ptr_read
    0x1e1197u, // delegate_vtable_read
    0x1e119au, // arg0_read
    0x1e119fu, // delegate_method_read
};

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t self_ptr() const { return this->gp[esi]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }

    std::uint32_t push_scratch_and_query_flag(std::uint32_t self, std::uint32_t target) {
        this->push(0x1e1170u, this->gp[ecx]);
        this->gp[eax] = this->gp[esp] + 0x3u;
        this->push(0x1e1175u, this->gp[eax]);
        this->gp[ecx] = self;
        this->call_routed(route, 0x1e1178u, 0x1e117du, target);
        return this->gp[eax];
    }

    bool is_zero_flag_byte(std::uint8_t b) {
        this->flags.minus(std::uint32_t(b), 0u, 1);
        return this->flags.zf;
    }

    bool is_nonzero_owner(std::uint32_t owner) {
        this->flags.logic(owner & owner, 4);
        return !this->flags.zf;
    }

    void call_refresh(std::uint32_t self, std::uint32_t target) {
        this->gp[ecx] = self;
        this->call_routed(route, 0x1e118bu, 0x1e1190u, target);
    }

    void push_arg1(std::uint32_t arg1) { this->push(0x1e1199u, arg1); }
    void push_arg0(std::uint32_t arg0) { this->push(0x1e119eu, arg0); }

    void call_delegate_method(std::uint32_t target) {
        this->call_routed(route, 0x1e119fu, 0x1e11a2u, target);
    }

    void finish() {
        this->gp[ecx] = this->pop(0x1e11a2u);
        this->ret(0x1e11a3u, logic::ret_pop_bytes);
        this->publish(0x1e11a3u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == owner_ptr_read || a == arg1_read || a == arg0_read) this->gp[eax] = value;
        else if (a == delegate_ptr_read) this->gp[ecx] = value;
        else if (a == delegate_vtable_read) this->gp[edx] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::havok_conveyor_contact_dispatch::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1e1170u, 0x1e11a3u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_havok_conveyor_contact_dispatch_detail
