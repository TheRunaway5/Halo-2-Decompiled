#pragma once
// Boundary adapter for MCPX APU GP enable toggle, 38E53D
// (native_tu15_sound_apu_gp_enable_systems.hpp).
// ABI: thiscall ECX (unused), stdcall (uint32_t enable) -> void (RET 4).
// Direct calls: run_383d70, run_383d92.
// HALO2_REFERENCE_SOUND_APU_GP_ENABLE=1 restores the translated body.
// HALO2_VERIFY_SOUND_APU_GP_ENABLE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_apu_gp_enable_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_apu_gp_enable_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_apu_gp_enable;
using Access = logic::sound_apu_gp_enable::Access;
using Outcome = logic::sound_apu_gp_enable::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_APU_GP_ENABLE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_APU_GP_ENABLE"); return v; }
enum Branch : unsigned {
    enabled,
    disabled,
    branch_count,
};
static_assert(unsigned(Outcome::disabled) == Branch::disabled);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound APU GP enable"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38e542u, 0x38e542u, 0x38e54eu, 0x38e555u, 0x38e562u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::mmio_control_write) + 1u);

template<class State, class RaiseChild, class LowerChild>
struct Adapter : Port<State> {
    RaiseChild &raise_child;
    LowerChild &lower_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, RaiseChild &rc, LowerChild &lc)
        : Port<State>(s, c, t, {}), raise_child(rc), lower_child(lc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t local_lock_flag_addr() const { return this->gp[ebp] + 0xfffffffcu; }
    std::uint32_t arg_enable_addr() const { return this->gp[ebp] + 0x08u; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }

    void prologue_begin() {
        auto &gp = this->gp;
        this->push(0x38e53du, gp[ebp]);
        gp[ebp] = gp[esp];
        this->push(0x38e540u, gp[ecx]);
        this->push(0x38e541u, gp[ecx]);
    }

    std::uint32_t clear_lock_flag(std::uint32_t old_val) { return this->flags.logic(old_val & 0u, 4); }

    void call_irql_raise() {
        this->gp[ecx] = this->gp[ebp] + 0xfffffff8u;
        this->call(0x38e549u, 0x38e54eu, logic::irql_raise_target, raise_child);
    }

    void zero_ecx() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
    }

    bool compute_updated_reg(std::uint32_t cur_reg, std::uint32_t arg_enable) {
        auto &gp = this->gp;
        this->flags.minus(arg_enable, gp[ecx], 4);
        const bool nz = !this->flags.zf;
        set_low_byte(gp[ecx], nz ? 1u : 0u);
        gp[ecx] = this->flags.logic(gp[ecx] ^ cur_reg, 4);
        gp[ecx] = this->flags.logic(gp[ecx] & logic::enable_bit_mask, 4);
        gp[ecx] = this->flags.logic(gp[ecx] ^ cur_reg, 4);
        return nz;
    }

    void call_irql_lower_and_finish() {
        auto &gp = this->gp;
        gp[ecx] = gp[ebp] + 0xfffffff8u;
        this->call(0x38e56bu, 0x38e570u, logic::irql_lower_target, lower_child);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x38e570u);
        this->ret(0x38e571u, logic::stack_cleanup_bytes);
        this->publish(0x38e571u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::mmio_control_read) this->gp[eax] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_apu_gp_enable::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class RaiseChild, class LowerChild>
bool bridge(State &s, Reference reference, RaiseChild raise_child, LowerChild lower_child) {
    return run_owner(s, 0x38e53du, 0x38e571u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, RaiseChild, LowerChild>(v, c, t, raise_child, lower_child);
        });
}
} // namespace halo2::native_sound_apu_gp_enable_detail
