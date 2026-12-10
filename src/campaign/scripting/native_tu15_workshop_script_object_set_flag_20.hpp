#pragma once
// Boundary adapter for workshop script object flag toggle, BE130
// (native_tu15_workshop_script_object_set_flag_20_systems.hpp).
// ABI: eax=object_handle, stdcall(uint8 enable) -> void, child BABA0, RET 4.
// HALO2_REFERENCE_WORKSHOP_SCRIPT_OBJECT_SET_FLAG_20=1 restores translated body.
// HALO2_VERIFY_WORKSHOP_SCRIPT_OBJECT_SET_FLAG_20=1 verifies against reference.
#include "campaign/scripting/native_tu15_workshop_script_object_set_flag_20_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_workshop_script_object_set_flag_20_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_workshop_script_object_set_flag_20;
using Access = logic::workshop_script_object_set_flag_20::Access;
using Outcome = logic::workshop_script_object_set_flag_20::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WORKSHOP_SCRIPT_OBJECT_SET_FLAG_20"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WORKSHOP_SCRIPT_OBJECT_SET_FLAG_20"); return v; }
enum Branch : unsigned { invalid_handle, flag_set, flag_cleared, branch_count };
static_assert(unsigned(Outcome::flag_cleared) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Workshop script object set flag 20"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xbe138u, 0xbe13eu, 0xbe141u, 0xbe14du, 0xbe156u, 0xbe160u, 0xbe171u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::flags_clr_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::obj_tbl_r: this->gp[ecx] = v; break;
        case Access::obj_data_r: this->gp[edx] = v; break;
        case Access::arg_flag_r: this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case Access::obj_ptr_r: this->gp[eax] = v; break;
        case Access::flags_r: this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog() {
        this->push(0xbe130u, this->gp[esi]);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    bool check_valid(std::uint32_t h) { this->flags.minus(h, 0xffffffffu, 4); return !this->flags.zf; }
    std::uint32_t compute_slot_off(std::uint32_t h) {
        this->gp[eax] = this->flags.logic(h & 0xffffu, 4);
        this->gp[eax] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[eax] * 4u;
    }
    std::uint32_t add_flags_off(std::uint32_t obj) {
        this->gp[eax] = this->flags.plus(obj, 4u, 4);
        return this->gp[eax];
    }
    bool test_enable(std::uint8_t en) { this->flags.logic(en & en, 1); return !this->flags.zf; }
    std::uint32_t set_bit(std::uint32_t cur) { this->gp[ecx] = this->flags.logic(cur | 0x100000u, 4); return this->gp[ecx]; }
    std::uint32_t clear_bit(std::uint32_t cur) { this->gp[ecx] = this->flags.logic(cur & 0xffefffffu, 4); return this->gp[ecx]; }
    void call_notify(std::uint32_t site, std::uint32_t next) {
        this->call_routed(route, site, next, logic::kNotifyHookTarget);
    }
    void epilog_set() {
        this->gp[esi] = this->pop(0xbe167u);
        this->ret(0xbe168u, 4u);
        this->publish(0xbe168u);
    }
    void epilog_skip() {
        this->gp[esi] = this->pop(0xbe178u);
        this->ret(0xbe179u, 4u);
        this->publish(0xbe179u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::workshop_script_object_set_flag_20::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0xbe130u, 0xbe179u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_workshop_script_object_set_flag_20_detail
