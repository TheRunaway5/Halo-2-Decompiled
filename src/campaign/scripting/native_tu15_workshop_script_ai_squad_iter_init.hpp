#pragma once
// Boundary adapter for AI squad-group tree iterator initializer, 20D070
// (native_tu15_workshop_script_ai_squad_iter_init_systems.hpp).
// ABI: eax=group_handle, ecx=iterator_ptr -> void, RET 0.
// HALO2_REFERENCE_WORKSHOP_SCRIPT_AI_SQUAD_ITER_INIT=1 restores translated body.
// HALO2_VERIFY_WORKSHOP_SCRIPT_AI_SQUAD_ITER_INIT=1 verifies against reference.
#include "campaign/scripting/native_tu15_workshop_script_ai_squad_iter_init_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_workshop_script_ai_squad_iter_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_workshop_script_ai_squad_iter_init;
using Access = logic::workshop_script_ai_squad_iter_init::Access;
using Outcome = logic::workshop_script_ai_squad_iter_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WORKSHOP_SCRIPT_AI_SQUAD_ITER_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WORKSHOP_SCRIPT_AI_SQUAD_ITER_INIT"); return v; }
enum Branch : unsigned { leaf_root, descended_children, branch_count };
static_assert(unsigned(Outcome::descended_children) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Workshop script ai squad iter init"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x20d070u, 0x20d07fu, 0x20d082u, 0x20d084u, 0x20d087u, 0x20d08eu,
    0x20d095u, 0x20d0a0u, 0x20d0adu, 0x20d0afu,
    0x20d0b7u, 0x20d0b9u, 0x20d0bcu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::next_squad_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t iter_ptr() const { return this->gp[ecx]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::tbl_r:
        case Access::first_squad_r: this->gp[edx] = v; break;
        case Access::data_loop_r: this->gp[edi] = v; break;
        case Access::child_init_r:
        case Access::child_loop_r:
        case Access::cur_final_r: this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t mul_index_save_edi() {
        this->gp[eax] = this->flags.logic(this->gp[eax] & 0xffffu, 4);
        this->gp[eax] = this->flags.product(this->gp[eax], 0x38u);
        this->push(0x20d07eu, this->gp[edi]);
        return this->gp[eax];
    }
    std::uint32_t add_base(std::uint32_t off, std::uint32_t base) {
        this->gp[eax] = this->flags.plus(off, base, 4);
        return this->gp[eax];
    }
    bool check_valid(std::uint32_t h) { this->flags.minus(h, 0xffffffffu, 4); return !this->flags.zf; }
    std::uint32_t compute_child_node(std::uint32_t child, std::uint32_t base) {
        this->gp[eax] = this->flags.logic(child & 0xffffu, 4);
        this->gp[eax] = this->flags.product(this->gp[eax], 0x38u);
        this->gp[eax] = this->flags.plus(this->gp[eax], base, 4);
        return this->gp[eax];
    }
    void epilog() {
        this->gp[edi] = this->pop(0x20d0bfu);
        this->ret(0x20d0c0u, 0u);
        this->publish(0x20d0c0u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::workshop_script_ai_squad_iter_init::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x20d070u, 0x20d0c0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_workshop_script_ai_squad_iter_init_detail
