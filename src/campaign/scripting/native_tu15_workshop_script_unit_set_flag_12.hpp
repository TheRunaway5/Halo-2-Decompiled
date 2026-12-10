#pragma once
// Boundary adapter for workshop script unit flag toggle, 11DB00
// (native_tu15_workshop_script_unit_set_flag_12_systems.hpp).
// ABI: eax=unit_handle, stdcall(uint8 arg) -> void, RET 4.
// HALO2_REFERENCE_WORKSHOP_SCRIPT_UNIT_SET_FLAG_12=1 restores translated body.
// HALO2_VERIFY_WORKSHOP_SCRIPT_UNIT_SET_FLAG_12=1 verifies against reference.
#include "campaign/scripting/native_tu15_workshop_script_unit_set_flag_12_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_workshop_script_unit_set_flag_12_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_workshop_script_unit_set_flag_12;
using Access = logic::workshop_script_unit_set_flag_12::Access;
using Outcome = logic::workshop_script_unit_set_flag_12::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WORKSHOP_SCRIPT_UNIT_SET_FLAG_12"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WORKSHOP_SCRIPT_UNIT_SET_FLAG_12"); return v; }
enum Branch : unsigned { invalid_handle, flag_set, flag_cleared, branch_count };
static_assert(unsigned(Outcome::flag_cleared) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Workshop script unit set flag 12"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x11db05u, 0x11db0bu, 0x11db0eu, 0x11db1au, 0x11db25u, 0x11db2fu, 0x11db3au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::flags_clr_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    std::uint32_t entry_handle() const { return this->gp[eax]; }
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

    bool check_valid(std::uint32_t h) { this->flags.minus(h, 0xffffffffu, 4); return !this->flags.zf; }
    std::uint32_t compute_slot_off(std::uint32_t h) {
        this->gp[eax] = this->flags.logic(h & 0xffffu, 4);
        this->gp[eax] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[eax] * 4u;
    }
    std::uint32_t add_flags_off(std::uint32_t unit) {
        this->gp[eax] = this->flags.plus(unit, 0x134u, 4);
        return this->gp[eax];
    }
    bool test_flag_zero(std::uint8_t b) { this->flags.logic(b & b, 1); return this->flags.zf; }
    std::uint32_t set_bit(std::uint32_t cur) { this->gp[ecx] = this->flags.logic(cur | 0x1000u, 4); return this->gp[ecx]; }
    std::uint32_t clear_bit(std::uint32_t cur) { this->gp[ecx] = this->flags.logic(cur & 0xffffefffu, 4); return this->gp[ecx]; }
    void epilog_set() { this->ret(0x11db31u, 4u); this->publish(0x11db31u); }
    void epilog_common() { this->ret(0x11db3cu, 4u); this->publish(0x11db3cu); }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::workshop_script_unit_set_flag_12::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x11db00u, 0x11db3cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_workshop_script_unit_set_flag_12_detail
