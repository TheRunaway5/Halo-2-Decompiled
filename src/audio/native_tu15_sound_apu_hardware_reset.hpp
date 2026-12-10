#pragma once
// Boundary adapter for MCPX APU hardware reset sequence, 38EC0E
// (native_tu15_sound_apu_hardware_reset_systems.hpp).
// ABI: thiscall ECX = ApuController* -> tail-calls run_38f3d4(this + 0x14).
// Direct calls: run_38eb16, run_38e53d, run_38e574, run_38e5ab, run_38e606, tail run_38f3d4.
// HALO2_REFERENCE_SOUND_APU_HARDWARE_RESET=1 restores the translated body.
// HALO2_VERIFY_SOUND_APU_HARDWARE_RESET=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_apu_hardware_reset_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_apu_hardware_reset_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_apu_hardware_reset;
using Access = logic::sound_apu_hardware_reset::Access;
using Outcome = logic::sound_apu_hardware_reset::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_APU_HARDWARE_RESET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_APU_HARDWARE_RESET"); return v; }
enum Branch : unsigned {
    reset_and_teardown,
    branch_count,
};
static_assert(unsigned(Outcome::reset_and_teardown) == Branch::reset_and_teardown);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound APU hardware reset"}; return v; }

template<class State, class IdleChild, class GpEnChild, class EpEnChild, class VpModeChild, class GpModeChild, class TailChild>
struct Adapter : Port<State> {
    IdleChild &idle_child;
    GpEnChild &gp_en_child;
    EpEnChild &ep_en_child;
    VpModeChild &vp_mode_child;
    GpModeChild &gp_mode_child;
    TailChild &tail_child;
    std::uint32_t dynamic_pc = 0u;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, IdleChild &ic, GpEnChild &ge, EpEnChild &ee,
            VpModeChild &vm, GpModeChild &gm, TailChild &tc)
        : Port<State>(s, c, t, {}), idle_child(ic), gp_en_child(ge), ep_en_child(ee),
          vp_mode_child(vm), gp_mode_child(gm), tail_child(tc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const {
        using enum Access;
        if (a == mmio_status_write) return dynamic_pc;
        if (a == mmio_zero_write) return 0x38ec6eu;
        return 0x38ec7bu;
    }

    void set_dynamic_pc(std::uint32_t pc) { dynamic_pc = pc; }

    void prologue_and_call_subsystems() {
        auto &gp = this->gp;
        this->push(0x38ec0eu, gp[esi]);
        this->push(0x38ec0fu, 1u);
        gp[esi] = gp[ecx];
        this->call(0x38ec13u, 0x38ec18u, logic::dsp_idle_wait_target, idle_child);
        this->push(0x38ec18u, 0u);
        gp[ecx] = gp[esi];
        this->call(0x38ec1cu, 0x38ec21u, logic::gp_enable_target, gp_en_child);
        this->push(0x38ec21u, 1u);
        gp[ecx] = gp[esi];
        this->call(0x38ec25u, 0x38ec2au, logic::ep_enable_target, ep_en_child);
        this->push(0x38ec2au, 0u);
        gp[ecx] = gp[esi];
        this->call(0x38ec2eu, 0x38ec33u, logic::vp_mode_target, vp_mode_child);
        this->push(0x38ec33u, 0u);
        gp[ecx] = gp[esi];
        this->call(0x38ec37u, 0x38ec3cu, logic::gp_mode_target, gp_mode_child);
    }

    std::uint32_t set_eax_clear_mask() {
        this->gp[eax] = logic::status_clear_mask;
        return this->gp[eax];
    }

    void prepare_channel_table_this() {
        this->gp[ecx] = this->gp[esi] + logic::channel_table_offset;
    }

    void pop_esi_and_tail_call_teardown() {
        this->gp[esi] = this->pop(0x38ec85u);
        if (this->cursor) *this->cursor = 0x38ec86u;
        this->enter(logic::teardown_all_target, tail_child);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_apu_hardware_reset::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class IdleChild, class GpEnChild, class EpEnChild, class VpModeChild, class GpModeChild, class TailChild>
bool bridge(State &s, Reference reference, IdleChild idle_child, GpEnChild gp_en_child, EpEnChild ep_en_child,
            VpModeChild vp_mode_child, GpModeChild gp_mode_child, TailChild tail_child) {
    return run_owner(s, 0x38ec0eu, 0x38ec86u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, IdleChild, GpEnChild, EpEnChild, VpModeChild, GpModeChild, TailChild>(
                v, c, t, idle_child, gp_en_child, ep_en_child, vp_mode_child, gp_mode_child, tail_child);
        });
}
} // namespace halo2::native_sound_apu_hardware_reset_detail
