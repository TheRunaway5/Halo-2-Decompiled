#pragma once
// Boundary adapter for AI squad-group tree iterator step, 20D0D0
// (native_tu15_workshop_script_ai_squad_iter_next_systems.hpp).
// ABI: ecx=iterator_ptr -> eax squad_ptr or 0, RET 0.
// HALO2_REFERENCE_WORKSHOP_SCRIPT_AI_SQUAD_ITER_NEXT=1 restores translated body.
// HALO2_VERIFY_WORKSHOP_SCRIPT_AI_SQUAD_ITER_NEXT=1 verifies against reference.
#include "campaign/scripting/native_tu15_workshop_script_ai_squad_iter_next_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_workshop_script_ai_squad_iter_next_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_workshop_script_ai_squad_iter_next;
using Access = logic::workshop_script_ai_squad_iter_next::Access;
using Outcome = logic::workshop_script_ai_squad_iter_next::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WORKSHOP_SCRIPT_AI_SQUAD_ITER_NEXT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WORKSHOP_SCRIPT_AI_SQUAD_ITER_NEXT"); return v; }
enum Branch : unsigned { null_exhausted, reached_root_end, yielded_direct, climbed_or_sibling_yielded, branch_count };
static_assert(unsigned(Outcome::climbed_or_sibling_yielded) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Workshop script ai squad iter next"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x20d0d0u, 0x20d0d7u, 0x20d0e0u, 0x20d0e5u, 0x20d0e7u,
    0x20d0ecu, 0x20d0f3u, 0x20d0f5u, 0x20d0f8u, 0x20d105u,
    0x20d110u, 0x20d11du, 0x20d11fu, 0x20d126u,
    0x20d128u, 0x20d12bu, 0x20d12eu,
    0x20d139u,
    0x20d143u, 0x20d146u, 0x20d14cu, 0x20d14fu, 0x20d161u, 0x20d164u, 0x20d167u, 0x20d16cu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::next_sq_yield_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t iter_ptr() const { return this->gp[ecx]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::grp_tbl_r:
        case Access::yield_sq_r: this->gp[edx] = v; break;
        case Access::cur_cmp_r:
        case Access::sibling_r:
        case Access::cur_parent_r:
        case Access::parent_hdl_r:
        case Access::child_sib_r:
        case Access::cur_after_sib_r:
        case Access::first_sq_r: this->gp[eax] = v; break;
        case Access::grp_data_up_r:
        case Access::grp_data_sib_r:
        case Access::sq_data_r: this->gp[edi] = v; break;
        case Access::sq_tbl_r:
        case Access::prev_sq_r: this->gp[esi] = v; break;
        case Access::sq_next_r:
            this->gp[edx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
            break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void prolog_save() {
        this->push(0x20d0d3u, this->gp[esi]);
        this->push(0x20d0d4u, this->gp[edi]);
    }
    bool check_nonzero(std::uint32_t v) { this->flags.minus(v, 0u, 4); return !this->flags.zf; }
    void init_neg1_esi() { this->gp[esi] = this->flags.logic(this->gp[esi] | 0xffffffffu, 4); }
    bool check_not_neg1(std::uint32_t v) { this->flags.minus(v, this->gp[esi], 4); return !this->flags.zf; }
    bool check_eq(std::uint32_t a, std::uint32_t b) { this->flags.minus(a, b, 4); return this->flags.zf; }
    std::uint32_t compute_group_node(std::uint32_t h, std::uint32_t gdata) {
        this->gp[eax] = this->flags.logic(h & 0xffffu, 4);
        this->gp[eax] = this->flags.product(this->gp[eax], 0x38u);
        this->gp[eax] = this->flags.plus(this->gp[eax], gdata, 4);
        return this->gp[eax];
    }
    std::uint32_t compute_squad_ptr(std::uint32_t sq_hdl, std::uint32_t sq_data) {
        this->gp[eax] = this->flags.logic(sq_hdl & 0xffffu, 4);
        this->gp[eax] = this->flags.product(this->gp[eax], 0x98u);
        this->gp[eax] = this->flags.plus(this->gp[eax], sq_data, 4);
        return this->gp[eax];
    }
    std::uint32_t pop_edi_sign_extend(std::uint16_t) {
        this->gp[edi] = this->pop(0x20d16bu);
        return this->gp[edx];
    }
    void epilog_yield() {
        this->gp[esi] = this->pop(0x20d16fu);
        this->ret(0x20d170u, 0u);
        this->publish(0x20d170u);
    }
    void epilog_null() {
        this->gp[edi] = this->pop(0x20d133u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[esi] = this->pop(0x20d136u);
        this->ret(0x20d137u, 0u);
        this->publish(0x20d137u);
    }
    void pop_edi_for_end() { this->gp[edi] = this->pop(0x20d138u); }
    void epilog_end_root() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[esi] = this->pop(0x20d141u);
        this->ret(0x20d142u, 0u);
        this->publish(0x20d142u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::workshop_script_ai_squad_iter_next::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x20d0d0u, 0x20d170u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_workshop_script_ai_squad_iter_next_detail
