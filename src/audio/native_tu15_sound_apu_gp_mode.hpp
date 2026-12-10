#pragma once
// Boundary adapter for MCPX APU Global Processor mode switch, 38E606
// (native_tu15_sound_apu_gp_mode_systems.hpp).
// ABI: thiscall ECX (unused), stdcall (uint32_t mode) -> void (RET 4).
// Direct calls: run_383d70, run_383d92.
// HALO2_REFERENCE_SOUND_APU_GP_MODE=1 restores the translated body.
// HALO2_VERIFY_SOUND_APU_GP_MODE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_apu_gp_mode_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_apu_gp_mode_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_apu_gp_mode;
using Access = logic::sound_apu_gp_mode::Access;
using Outcome = logic::sound_apu_gp_mode::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_APU_GP_MODE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_APU_GP_MODE"); return v; }
enum Branch : unsigned {
    mode_0,
    mode_1,
    mode_2,
    mode_3,
    mode_4,
    mode_5,
    mode_default,
    branch_count,
};
static_assert(unsigned(Outcome::mode_default) == Branch::mode_default);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound APU GP mode"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38e60bu, 0x38e60bu, 0x38e617u, 0x38e61du, 0x38e656u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::mmio_mode_write) + 1u);

template<class State, class RaiseChild, class LowerChild>
struct Adapter : Port<State> {
    RaiseChild &raise_child;
    LowerChild &lower_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, RaiseChild &rc, LowerChild &lc)
        : Port<State>(s, c, t, {}), raise_child(rc), lower_child(lc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t local_lock_flag_addr() const { return this->gp[ebp] + 0xfffffffcu; }
    std::uint32_t arg_mode_addr() const { return this->gp[ebp] + 0x08u; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }

    void prologue_begin() {
        auto &gp = this->gp;
        this->push(0x38e606u, gp[ebp]);
        gp[ebp] = gp[esp];
        this->push(0x38e609u, gp[ecx]);
        this->push(0x38e60au, gp[ecx]);
    }

    std::uint32_t clear_lock_flag(std::uint32_t old_val) { return this->flags.logic(old_val & 0u, 4); }

    void call_irql_raise() {
        this->gp[ecx] = this->gp[ebp] + 0xfffffff8u;
        this->call(0x38e612u, 0x38e617u, logic::irql_raise_target, raise_child);
    }

    bool sub_mode_zero(std::uint32_t mode) {
        this->gp[eax] = this->flags.minus(mode, 0u, 4);
        return this->flags.zf;
    }

    bool dec_mode_is_zero() {
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        return this->flags.zf;
    }

    void apply_mode0(std::uint32_t reg) {
        this->gp[ecx] = this->flags.logic(reg & logic::mode0_and_mask, 4);
    }

    void apply_mode1(std::uint32_t reg) {
        this->gp[ecx] = this->flags.logic(reg & logic::mode1_and_mask, 4);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | logic::mode1_or_mask, 4);
    }

    void apply_mode2(std::uint32_t reg) {
        this->gp[ecx] = this->flags.logic(reg & logic::mode2_and_mask, 4);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | logic::mode2_or_mask, 4);
    }

    void apply_mode3(std::uint32_t reg) {
        this->gp[ecx] = this->flags.logic(reg | logic::mode3_or_mask, 4);
    }

    void apply_mode4(std::uint32_t reg) {
        this->gp[ecx] = this->flags.logic(reg | logic::mode4_or_mask, 4);
    }

    void apply_mode5(std::uint32_t reg) {
        this->gp[ecx] = this->flags.logic(reg & logic::mode5_and_mask, 4);
    }

    void call_irql_lower_and_finish() {
        auto &gp = this->gp;
        gp[ecx] = gp[ebp] + 0xfffffff8u;
        this->call(0x38e65fu, 0x38e664u, logic::irql_lower_target, lower_child);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x38e664u);
        this->ret(0x38e665u, logic::stack_cleanup_bytes);
        this->publish(0x38e665u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::mode_arg_read) this->gp[eax] = v;
        else if (a == Access::mmio_mode_read) this->gp[ecx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_apu_gp_mode::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class RaiseChild, class LowerChild>
bool bridge(State &s, Reference reference, RaiseChild raise_child, LowerChild lower_child) {
    return run_owner(s, 0x38e606u, 0x38e665u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, RaiseChild, LowerChild>(v, c, t, raise_child, lower_child);
        });
}
} // namespace halo2::native_sound_apu_gp_mode_detail
