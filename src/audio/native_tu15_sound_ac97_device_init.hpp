#pragma once
// Boundary adapter for AC97 codec device initialization, 38F45F
// (native_tu15_sound_ac97_device_init_systems.hpp).
// ABI: thiscall ECX = Ac97Device*, stdcall (uint32_t flags) -> EAX = HRESULT (RET 4).
// Calls 0x38ED2C (direct or dispatched), run_38edad, run_38ed90, kernel IAT dispatches,
// and codec_action_write (or normal write in ac97_output).
// HALO2_REFERENCE_SOUND_AC97_DEVICE_INIT=1 restores the translated body.
// HALO2_VERIFY_SOUND_AC97_DEVICE_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_ac97_device_init_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_device_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_device_init;
using Access = logic::sound_ac97_device_init::Access;
using Outcome = logic::sound_ac97_device_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_DEVICE_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_DEVICE_INIT"); return v; }
enum Branch : unsigned {
    codec_not_present,
    codec_reset_failed,
    interrupt_connect_failed,
    reg1_write_failed,
    reg12_write_failed,
    initialized_with_dpc,
    initialized_no_dpc,
    branch_count,
};
static_assert(unsigned(Outcome::initialized_no_dpc) == Branch::initialized_no_dpc);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 device init"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38f462u, 0x38f469u, 0x38f492u, 0x38f4a7u, 0x38f4b7u, 0x38f4c4u,
    0x38f4ceu, 0x38f4deu, 0x38f4e5u, 0x38f529u, 0x38f52fu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::reg_shutdown_iat_read) + 1u);

template<class State, class ProbeChild, class ResetChild, class WriteChild, class Dispatch, class CodecWrite>
struct Adapter : Port<State> {
    ProbeChild &probe_child;
    ResetChild &reset_child;
    WriteChild &write_child;
    Dispatch &dispatch_child;
    CodecWrite &codec_write;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, ProbeChild &pc, ResetChild &rc,
            WriteChild &wc, Dispatch &dc, CodecWrite &cw)
        : Port<State>(s, c, t, {}), probe_child(pc), reset_child(rc), write_child(wc),
          dispatch_child(dc), codec_write(cw) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t ebp_off(std::uint32_t off) const { return this->gp[ebp] + off; }

    void dispatch_at(std::uint32_t target, std::uint32_t site, std::uint32_t ret_pc) {
        this->push(site, ret_pc);
        this->enter(target, [&](State &st) { dispatch_child(st, target, site, false); });
    }

    void prologue_begin() {
        this->push(0x38f45fu, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
    }

    void save_ebx_edi(std::uint32_t dev_this) {
        this->push(0x38f465u, this->gp[ebx]);
        this->push(0x38f466u, this->gp[edi]);
        this->gp[edi] = dev_this;
    }

    bool call_codec_probe() {
        this->call(0x38f46cu, 0x38f471u, logic::codec_probe_target, probe_child);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return !this->flags.zf;
    }

    void set_nodriver_and_finish_no_esi() {
        this->gp[ebx] = logic::hresult_nodriver;
        finish_no_esi();
    }

    bool call_codec_reset(std::uint32_t dev_this) {
        this->gp[ecx] = dev_this;
        this->call(0x38f481u, 0x38f486u, logic::codec_reset_target, reset_child);
        this->gp[ebx] = this->gp[eax];
        this->flags.logic(this->gp[ebx] & this->gp[ebx], 4);
        return this->flags.sf == this->flags.of;
    }

    void zero_eax() { this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4); }

    void step_dma_loop() {
        this->gp[eax] = this->flags.plus(this->gp[eax], 4u, 4);
        this->flags.minus(this->gp[eax], 8u, 4);
    }

    void write_dma_reset(std::uint32_t addr) {
        this->at(0x38f49eu);
        codec_write(this->s, 0x38f49eu, addr, 1u, 2u);
        if (this->trace) this->trace->events.push_back({1, 0x38f49eu, addr, 1u, 2u});
    }

    bool bit0_clear(std::uint32_t b) {
        this->flags.logic((b & 0xffu) & 1u, 1);
        return this->flags.zf;
    }

    void push_dpc_args(std::uint32_t dev_this) {
        this->push(0x38f4adu, dev_this);
        this->push(0x38f4aeu, logic::dpc_routine_addr);
        this->gp[eax] = dev_this + 0x1cu;
        this->push(0x38f4b6u, this->gp[eax]);
    }

    void dispatch_init_dpc(std::uint32_t fn) { dispatch_at(fn, 0x38f4b7u, 0x38f4bdu); }

    void push_esi_and_irq_vec_args() {
        this->push(0x38f4bdu, this->gp[esi]);
        this->gp[eax] = this->gp[ebp] + 8u;
        this->push(0x38f4c1u, this->gp[eax]);
        this->push(0x38f4c2u, 6u);
    }

    void dispatch_get_irq_vec(std::uint32_t fn) { dispatch_at(fn, 0x38f4c4u, 0x38f4cau); }

    void push_init_irq_head() {
        this->push(0x38f4cau, 1u);
        this->push(0x38f4ccu, 0u);
    }

    void push_init_irq_tail(std::uint32_t irq_val, std::uint32_t dev_this) {
        this->push(0x38f4ceu, irq_val);
        this->gp[esi] = logic::interrupt_object_global;
        this->push(0x38f4d6u, this->gp[eax]);
        this->push(0x38f4d7u, dev_this);
        this->push(0x38f4d8u, logic::isr_routine_addr);
        this->push(0x38f4ddu, this->gp[esi]);
    }

    void dispatch_init_irq(std::uint32_t fn) { dispatch_at(fn, 0x38f4deu, 0x38f4e4u); }

    void push_connect_irq_arg() { this->push(0x38f4e4u, this->gp[esi]); }

    bool dispatch_connect_irq_ok(std::uint32_t fn) {
        auto &gp = this->gp;
        dispatch_at(fn, 0x38f4e5u, 0x38f4ebu);
        this->flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        gp[esi] = logic::hresult_e_fail;
        if (this->flags.zf) gp[ebx] = gp[esi];
        this->flags.logic(gp[ebx] & gp[ebx], 4);
        return this->flags.sf == this->flags.of;
    }

    bool call_write_reg1_ok() {
        auto &gp = this->gp;
        this->push(0x38f4fau, 0u);
        this->push(0x38f4fcu, 1u);
        this->call(0x38f4feu, 0x38f503u, logic::codec_write_target, write_child);
        this->flags.logic(gp[eax] & gp[eax], 4);
        if (this->flags.zf) gp[ebx] = gp[esi];
        this->flags.logic(gp[ebx] & gp[ebx], 4);
        return this->flags.sf == this->flags.of;
    }

    bool call_write_reg12_ok() {
        auto &gp = this->gp;
        this->push(0x38f50du, 0x808u);
        this->push(0x38f512u, 0x0cu);
        this->call(0x38f514u, 0x38f519u, logic::codec_write_target, write_child);
        this->flags.logic(gp[eax] & gp[eax], 4);
        if (this->flags.zf) gp[ebx] = gp[esi];
        this->flags.logic(gp[ebx] & gp[ebx], 4);
        return this->flags.sf == this->flags.of;
    }

    std::uint32_t push_shutdown_args(std::uint32_t dev_this) {
        this->gp[eax] = dev_this + 0x0cu;
        this->push(0x38f526u, 1u);
        this->push(0x38f528u, this->gp[eax]);
        return this->gp[eax];
    }

    void dispatch_reg_shutdown(std::uint32_t fn) { dispatch_at(fn, 0x38f52fu, 0x38f535u); }

    void finish_with_esi() {
        this->gp[esi] = this->pop(0x38f535u);
        finish_no_esi();
    }

    void finish_no_esi() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x38f536u);
        gp[eax] = gp[ebx];
        gp[ebx] = this->pop(0x38f539u);
        gp[ebp] = this->pop(0x38f53au);
        this->ret(0x38f53bu, logic::stack_cleanup_bytes);
        this->publish(0x38f53bu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_flags_read) this->gp[eax] = v;
        else if (a == Access::dma_chan_off_read) this->gp[ecx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_ac97_device_init::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class ProbeChild, class ResetChild, class WriteChild, class Dispatch, class CodecWrite>
bool bridge(State &s, Reference reference, ProbeChild probe_child, ResetChild reset_child,
            WriteChild write_child, Dispatch dispatch_child, CodecWrite codec_write) {
    return run_owner(s, 0x38f45fu, 0x38f53bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, ProbeChild, ResetChild, WriteChild, Dispatch, CodecWrite>(
                v, c, t, probe_child, reset_child, write_child, dispatch_child, codec_write);
        });
}
} // namespace halo2::native_sound_ac97_device_init_detail
