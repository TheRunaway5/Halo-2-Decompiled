#pragma once
// Boundary adapter for recursive unit/passenger active weapon lookup, CE260.
#include "campaign/ai/native_tu15_ai_object_callbacks_find_unit_active_weapon_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_ai_object_callbacks_find_unit_active_weapon_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ai_object_callbacks_find_unit_active_weapon;
using Access = logic::ai_object_callbacks_find_unit_active_weapon::Access;
using Outcome = logic::ai_object_callbacks_find_unit_active_weapon::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_FIND_UNIT_ACTIVE_WEAPON"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_FIND_UNIT_ACTIVE_WEAPON"); return v; }
enum Branch : unsigned { direct_weapon_found, no_children, child_recursed_found, not_found_after_children, branch_count };
static_assert(unsigned(Outcome::not_found_after_children) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks find unit active weapon"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xce261u, 0xce272u, 0xce278u, 0xce27eu, 0xce282u, 0xce296u, 0xce2a4u, 0xce2b1u,
    0xce2bbu, 0xce2beu, 0xce2c2u, 0xce2cau, 0xce2dbu, 0xce2deu, 0xce2e2u, 0xce2f3u,
    0xce2f5u, 0xce303u, 0xce307u, 0xce322u, 0xce328u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::child_next_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::arg_unit_r: case Access::arg_out_owner_2_r: this->gp[ebx] = v; break;
        case Access::obj_hdr_1_r: case Access::obj_hdr_reload_r: this->gp[edi] = v; break;
        case Access::obj_data_1_r: case Access::obj_datum_1_r: case Access::arg_out_owner_1_r:
        case Access::obj_data_2_r: case Access::tag_table_r: case Access::child_tflags_r:
            this->gp[eax] = v; break;
        case Access::unit_weapon_r: case Access::child_datum_r: this->gp[esi] = v; break;
        case Access::obj_datum_2_r: case Access::child_data_r: case Access::child_tag_r: case Access::child_tdef_r:
            this->gp[ecx] = v; break;
        case Access::child_type_r:
            this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case Access::first_child_r: case Access::child_next_r: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void push_ebx() { this->push(0xce260u, this->gp[ebx]); }
    std::uint32_t save_regs_and_slot3(std::uint32_t unit_h) {
        this->push(0xce265u, this->gp[ebp]);
        this->push(0xce266u, this->gp[esi]);
        this->gp[eax] = this->flags.logic(unit_h & 0xffffu, 4);
        this->gp[ecx] = this->gp[eax] + this->gp[eax] * 2u;
        this->push(0xce271u, this->gp[edi]);
        return this->gp[ecx];
    }
    std::uint32_t shift_slot12(std::uint32_t slot3) {
        this->gp[ecx] = this->flags.shift(slot3, 2u, 4);
        return this->gp[ecx];
    }
    bool init_neg1_and_has_wslot(std::uint8_t w8) {
        const std::uint16_t sx16 = static_cast<std::uint16_t>(static_cast<std::int16_t>(static_cast<std::int8_t>(w8)));
        this->gp[edx] = (this->gp[edx] & ~0xffffu) | sx16;
        this->gp[esi] = this->flags.logic(this->gp[esi] | 0xffffffffu, 4);
        this->flags.minus(sx16, 0xffffu, 2);
        return !this->flags.zf;
    }
    std::uint32_t sign_extend_wslot() {
        this->gp[edx] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(this->gp[edx] & 0xffffu)));
        return this->gp[edx];
    }
    bool copy_ebp_and_is_valid_weapon(std::uint32_t w) {
        this->flags.minus(w, 0xffffffffu, 4);
        this->gp[ebp] = w;
        return !this->flags.zf;
    }
    bool is_nonzero_eax(std::uint32_t v) { this->flags.logic(v & v, 4); return !this->flags.zf; }
    void pop_edi_before_store() { this->gp[edi] = this->pop(0xce2b0u); }
    void finish_direct_written() {
        this->gp[esi] = this->pop(0xce2b3u);
        this->gp[eax] = this->gp[ebp];
        this->gp[ebp] = this->pop(0xce2b6u);
        this->gp[ebx] = this->pop(0xce2b7u);
        this->ret(0xce2b8u, 8u);
        this->publish(0xce2b8u);
    }
    bool is_valid_edx(std::uint32_t v) { this->flags.minus(v, 0xffffffffu, 4); return !this->flags.zf; }
    std::uint32_t child_slot3(std::uint32_t c) {
        this->gp[ecx] = this->flags.logic(c & 0xffffu, 4);
        this->gp[eax] = this->gp[ecx] + this->gp[ecx] * 2u;
        return this->gp[eax];
    }
    bool is_unit_type(std::uint8_t ct) {
        this->gp[eax] = this->flags.shift(1u, ct, 4);
        this->flags.logic((this->gp[eax] & 0xffu) & 3u, 1);
        return !this->flags.zf;
    }
    std::uint32_t tag_off_ecx(std::uint32_t tag) {
        this->gp[ecx] = this->flags.logic(tag & 0xffffu, 4);
        this->gp[ecx] = this->flags.shift(this->gp[ecx], 4u, 4);
        return this->gp[ecx];
    }
    bool flag_bit27_set(std::uint32_t f) {
        this->gp[eax] = this->flags.right(f, 0x1bu, 4, false);
        this->flags.logic((this->gp[eax] & 0xffu) & 1u, 1);
        return !this->flags.zf;
    }
    std::uint32_t call_self(std::uint32_t out_owner, std::uint32_t child) {
        this->push(0xce314u, out_owner);
        this->push(0xce315u, child);
        this->call_routed(route, 0xce316u, 0xce31bu, logic::kSelfRecurseTarget);
        return this->gp[eax];
    }
    bool set_ebp_and_valid(std::uint32_t found) {
        this->gp[ebp] = found;
        this->flags.minus(found, 0xffffffffu, 4);
        return !this->flags.zf;
    }
    void finish_common() {
        this->gp[edi] = this->pop(0xce330u);
        this->gp[esi] = this->pop(0xce331u);
        this->gp[eax] = this->gp[ebp];
        this->gp[ebp] = this->pop(0xce334u);
        this->gp[ebx] = this->pop(0xce335u);
        this->ret(0xce336u, 8u);
        this->publish(0xce336u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_find_unit_active_weapon::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0xce260u, 0xce336u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ai_object_callbacks_find_unit_active_weapon_detail
