#pragma once
// Boundary adapter for unit or mounted-vehicle weapon resolution, E77D0.
#include "campaign/ai/native_tu15_ai_object_callbacks_resolve_unit_or_vehicle_weapon_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_ai_object_callbacks_resolve_unit_or_vehicle_weapon_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ai_object_callbacks_resolve_unit_or_vehicle_weapon;
using Access = logic::ai_object_callbacks_resolve_unit_or_vehicle_weapon::Access;
using Outcome = logic::ai_object_callbacks_resolve_unit_or_vehicle_weapon::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_RESOLVE_UNIT_OR_VEHICLE_WEAPON"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_RESOLVE_UNIT_OR_VEHICLE_WEAPON"); return v; }
enum Branch : unsigned { vehicle_weapon_found, unit_own_weapon, no_weapon, branch_count };
static_assert(unsigned(Outcome::no_weapon) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks resolve unit or vehicle weapon"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xe77d1u, 0xe77d7u, 0xe77e8u, 0xe77ecu, 0xe77ffu, 0xe7803u, 0xe7814u,
    0xe7829u, 0xe782cu, 0xe7830u, 0xe7844u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::unit_weapon_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::obj_hdr_r: this->gp[ebp] = v; break;
        case Access::obj_data_1_r: case Access::obj_data_2_r: this->gp[ecx] = v; break;
        case Access::unit_datum_1_r: case Access::unit_weapon_r: this->gp[eax] = v; break;
        case Access::parent_handle_r: this->gp[edx] = v; break;
        case Access::parent_datum_r: this->gp[edi] = v; break;
        case Access::parent_type_r: this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case Access::unit_datum_2_r: this->gp[esi] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void push_ebp() { this->push(0xe77d0u, this->gp[ebp]); }
    std::uint32_t compute_unit_slot12() {
        this->gp[eax] = this->flags.logic(this->gp[ebx] & 0xffffu, 4);
        this->push(0xe77e1u, this->gp[esi]);
        this->gp[esi] = this->gp[eax] + this->gp[eax] * 2u;
        this->gp[esi] = this->flags.shift(this->gp[esi], 2u, 4);
        return this->gp[esi];
    }
    bool check_parent_and_push_edi(std::uint32_t p) {
        this->flags.minus(p, 0xffffffffu, 4);
        this->push(0xe77f2u, this->gp[edi]);
        return !this->flags.zf;
    }
    std::uint32_t parent_slot3(std::uint32_t p) {
        this->gp[eax] = this->flags.logic(p & 0xffffu, 4);
        this->gp[eax] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[eax];
    }
    bool is_unit_type(std::uint8_t pt) {
        this->gp[eax] = this->flags.shift(1u, pt, 4);
        this->flags.logic((this->gp[eax] & 0xffu) & 3u, 1);
        return !this->flags.zf;
    }
    bool matches_unit_ebx(std::uint32_t drv) {
        this->flags.minus(drv, this->gp[ebx], 4);
        return this->flags.zf;
    }
    bool call_find_vehicle_weapon(std::uint32_t parent) {
        this->push(0xe781cu, 0u);
        this->push(0xe781eu, parent);
        this->call_routed(route, 0xe781fu, 0xe7824u, logic::kFindActiveWeaponTarget);
        this->flags.minus(this->gp[eax], 0xffffffffu, 4);
        return !this->flags.zf;
    }
    bool init_neg1_and_has_wslot(std::uint8_t w8) {
        const std::uint16_t sx16 = static_cast<std::uint16_t>(static_cast<std::int16_t>(static_cast<std::int8_t>(w8)));
        this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | sx16;
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        this->flags.minus(sx16, 0xffffu, 2);
        return !this->flags.zf;
    }
    std::uint32_t sign_extend_wslot() {
        this->gp[edx] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(this->gp[ecx] & 0xffffu)));
        return this->gp[edx];
    }
    void finish() {
        this->gp[edi] = this->pop(0xe784bu);
        this->gp[esi] = this->pop(0xe784cu);
        this->gp[ebp] = this->pop(0xe784du);
        this->ret(0xe784eu, 0u);
        this->publish(0xe784eu);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_resolve_unit_or_vehicle_weapon::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0xe77d0u, 0xe784eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ai_object_callbacks_resolve_unit_or_vehicle_weapon_detail
