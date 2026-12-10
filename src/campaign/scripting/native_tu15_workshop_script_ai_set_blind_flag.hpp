#pragma once
// Boundary adapter for workshop script AI blind flag toggle, 27F760
// (native_tu15_workshop_script_ai_set_blind_flag_systems.hpp).
// ABI: eax=ai_ref, stdcall(uint8 enable) -> void, direct children 27CA60, 20D0D0, RET 4.
// HALO2_REFERENCE_WORKSHOP_SCRIPT_AI_SET_BLIND_FLAG=1 restores translated body.
// HALO2_VERIFY_WORKSHOP_SCRIPT_AI_SET_BLIND_FLAG=1 verifies against reference.
#include "campaign/scripting/native_tu15_workshop_script_ai_set_blind_flag_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_workshop_script_ai_set_blind_flag_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_workshop_script_ai_set_blind_flag;
using Access = logic::workshop_script_ai_set_blind_flag::Access;
using Outcome = logic::workshop_script_ai_set_blind_flag::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WORKSHOP_SCRIPT_AI_SET_BLIND_FLAG"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WORKSHOP_SCRIPT_AI_SET_BLIND_FLAG"); return v; }
enum Branch : unsigned { disabled_or_invalid, single_squad_updated, group_squads_updated, branch_count };
static_assert(unsigned(Outcome::group_squads_updated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Workshop script ai set blind flag"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x27f760u, 0x27f766u, 0x27f782u,
    0x27f788u, 0x27f78eu, 0x27f796u, 0x27f7a5u, 0x27f7a9u,
    0x27f7b7u, 0x27f7bbu,
    0x27f7c3u, 0x27f7cbu, 0x27f7cbu, 0x27f7d1u, 0x27f7d1u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::fl_clr_w) + 1u);

template<class State, class InitChild, class NextChild>
struct Adapter : Port<State> {
    InitChild &init_child;
    NextChild &next_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, InitChild &ic, NextChild &nc)
        : Port<State>(s, c, t, {}), init_child(ic), next_child(nc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::ai_globals_r: this->gp[ecx] = v; break;
        case Access::ai_enabled_r: this->gp[edx] = (this->gp[edx] & ~0xffu) | (v & 0xffu); break;
        case Access::sq_tbl_r: this->gp[esi] = v; break;
        case Access::single_idx_r: this->gp[eax] = v; break;
        case Access::grp_sq_hdl_r: this->gp[edx] = v; break;
        case Access::arg_enable_r: this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter_frame() { this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], 0x20u, 4); }
    bool check_ai_enabled(std::uint8_t en) { this->flags.logic(en & en, 1); return !this->flags.zf; }
    bool push_edi_check_ref() {
        this->push(0x27f770u, this->gp[edi]);
        this->gp[edi] = this->flags.logic(this->gp[edi] | 0xffffffffu, 4);
        this->flags.minus(this->gp[eax], this->gp[edi], 4);
        return !this->flags.zf;
    }
    void call_iter_init() {
        this->push(0x27f778u, this->gp[esi]);
        this->gp[ecx] = this->gp[Register::esp] + 8u;
        this->call(0x27f77du, 0x27f782u, 0x27ca60u, init_child);
    }
    bool is_neg1(std::uint32_t v) { this->flags.minus(v, this->gp[edi], 4); return this->flags.zf; }
    std::uint32_t mul_squad_idx(std::uint32_t idx) {
        this->gp[eax] = this->flags.logic(idx & 0xffffu, 4);
        this->gp[eax] = this->flags.product(this->gp[eax], 0x98u);
        return this->gp[eax];
    }
    std::uint32_t add_sq_base(std::uint32_t off, std::uint32_t sdata) {
        this->gp[eax] = this->flags.plus(off, sdata, 4);
        return this->gp[eax];
    }
    std::uint32_t call_iter_next() {
        this->gp[ecx] = this->gp[Register::esp] + 8u;
        this->call(0x27f7b2u, 0x27f7b7u, 0x20d0d0u, next_child);
        return this->gp[eax];
    }
    bool test_sq_nonnull(std::uint32_t sq) { this->flags.logic(sq & sq, 4); return !this->flags.zf; }
    bool test_arg_nonzero(std::uint8_t b) { this->flags.logic(b & b, 1); return !this->flags.zf; }
    std::uint8_t or_bit2(std::uint8_t cur) { return std::uint8_t(this->flags.logic(cur | 2u, 1)); }
    std::uint8_t and_not_bit2(std::uint8_t cur) { return std::uint8_t(this->flags.logic(cur & 0xfdu, 1)); }
    void leave_frame_all() { this->gp[esi] = this->pop(0x27f7d7u); leave_frame_edi(); }
    void leave_frame_edi() { this->gp[edi] = this->pop(0x27f7d8u); leave_frame_no_pop(); }
    void leave_frame_no_pop() {
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0x20u, 4);
        this->ret(0x27f7dcu, 4u);
        this->publish(0x27f7dcu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::workshop_script_ai_set_blind_flag::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class InitChild, class NextChild>
bool bridge(State &s, Reference reference, InitChild init_child, NextChild next_child) {
    return run_owner(s, 0x27f760u, 0x27f7dcu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, InitChild, NextChild>(v, c, t, init_child, next_child);
        });
}
} // namespace halo2::native_workshop_script_ai_set_blind_flag_detail
