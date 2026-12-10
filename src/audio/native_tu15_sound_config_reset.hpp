#pragma once
// Boundary adapter for sound hardware configuration reset, 388A1D
// (native_tu15_sound_config_reset_systems.hpp).
// ABI: ECX = this (RET 0); calls direct run_38e75b and dispatches 38E606/38EFEA/38E2E0/38F0AA.
// HALO2_REFERENCE_SOUND_CONFIG_RESET=1 restores the translated body.
// HALO2_VERIFY_SOUND_CONFIG_RESET=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_config_reset_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_config_reset_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_config_reset;
using Access = logic::sound_config_reset::Access;
using Outcome = logic::sound_config_reset::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CONFIG_RESET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CONFIG_RESET"); return v; }
enum Branch : unsigned { neither_dsp, gp_only, ep_only, both_dsps, branch_count };
static_assert(unsigned(Outcome::both_dsps) == Branch::both_dsps);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound config reset"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x388a1du, 0x388a1du, 0x388a33u, 0x388a3fu, 0x388a54u, 0x388a63u, 0x388a71u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::start_ep_read) + 1u);

template<class State, class Dispatch, class FifoChild> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    FifoChild &fifo_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d, FifoChild &fc)
        : Port<State>(s, c, t, {}), dispatch_child(d), fifo_child(fc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t inc_counter(std::uint32_t v) {
        return this->flags.increment(v, 4, false);
    }

    std::uint32_t enter_and_suspend(std::uint32_t self_in) {
        auto &gp = this->gp;
        this->push(0x388a23u, gp[esi]);
        gp[esi] = self_in;
        this->push(0x388a26u, gp[edi]);
        gp[edi] = self_in + offsetof(logic::SoundDeviceLayout, apu_subobject);
        this->push(0x388a2au, 0u);
        gp[ecx] = gp[edi];
        this->call(0x388a2eu, 0x388a33u, logic::apu_state_ctrl_target,
                   [&](State &st) { dispatch_child(st, logic::apu_state_ctrl_target, 0x388a2eu, false); });
        return gp[edi];
    }

    bool test_nonzero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    void call_stop_gp() {
        this->call(0x388a3au, 0x388a3fu, logic::dsp_stop_target,
                   [&](State &st) { dispatch_child(st, logic::dsp_stop_target, 0x388a3au, false); });
    }

    void call_stop_ep() {
        this->call(0x388a46u, 0x388a4bu, logic::dsp_stop_target,
                   [&](State &st) { dispatch_child(st, logic::dsp_stop_target, 0x388a46u, false); });
    }

    void call_fifo_config(std::uint32_t apu) {
        this->gp[ecx] = apu;
        this->call(0x388a4du, 0x388a52u, logic::apu_fifo_config_target, fifo_child);
    }

    void set_ecx(std::uint32_t v) { this->gp[ecx] = v; }

    void call_apu_reset() {
        this->call(0x388a5eu, 0x388a63u, logic::apu_reset_target,
                   [&](State &st) { dispatch_child(st, logic::apu_reset_target, 0x388a5eu, false); });
    }

    void call_start_gp() {
        this->push(0x388a6au, logic::dsp_start_arg);
        this->call(0x388a6cu, 0x388a71u, logic::dsp_start_target,
                   [&](State &st) { dispatch_child(st, logic::dsp_start_target, 0x388a6cu, false); });
    }

    void call_start_ep() {
        this->push(0x388a78u, logic::dsp_start_arg);
        this->call(0x388a7au, 0x388a7fu, logic::dsp_start_target,
                   [&](State &st) { dispatch_child(st, logic::dsp_start_target, 0x388a7au, false); });
    }

    void resume_and_finish(std::uint32_t apu) {
        this->push(0x388a7fu, 1u);
        this->gp[ecx] = apu;
        this->call(0x388a83u, 0x388a88u, logic::apu_state_ctrl_target,
                   [&](State &st) { dispatch_child(st, logic::apu_state_ctrl_target, 0x388a83u, false); });
        this->gp[edi] = this->pop(0x388a88u);
        this->gp[esi] = this->pop(0x388a89u);
        this->ret(0x388a8au, 0u);
        this->publish(0x388a8au);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == stop_gp_read || a == stop_ep_read || a == start_gp_read || a == start_ep_read) {
            this->gp[ecx] = v;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_config_reset::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch, class FifoChild>
bool bridge(State &s, Reference reference, Dispatch dispatch_child, FifoChild fifo_child) {
    return run_owner(s, 0x388a1du, 0x388a8au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch, FifoChild>(v, c, t, dispatch_child, fifo_child);
        });
}
} // namespace halo2::native_sound_config_reset_detail
