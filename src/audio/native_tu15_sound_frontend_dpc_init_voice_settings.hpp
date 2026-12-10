#pragma once
// Boundary adapter for DirectSound voice settings initialization, 386EAA
// (native_tu15_sound_frontend_dpc_init_voice_settings_systems.hpp).
// ABI: thiscall (ECX = voice, [ESP+4] = flags, [ESP+8] = fmt, [ESP+C] = mixbins) -> HRESULT, RET 12.
#include "audio/native_tu15_sound_frontend_dpc_init_voice_settings_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_init_voice_settings_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_init_voice_settings;
using Access = logic::sound_frontend_dpc_init_voice_settings::Access;
using Outcome = logic::sound_frontend_dpc_init_voice_settings::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_INIT_VOICE_SETTINGS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_INIT_VOICE_SETTINGS"); return v; }
enum Branch : unsigned { oom_3d_alloc, oom_i3dl2_alloc, initialized_auto_bins, initialized_explicit_bins, branch_count };
static_assert(unsigned(Outcome::initialized_explicit_bins) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC init voice settings"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x386eaau, 0x386eb9u, 0x386ebeu, 0x386ecau, 0x386ef8u, 0x386f13u, 0x386f29u, 0x386f2fu, 0x386f35u,
    0x386f3cu, 0x386f44u, 0x386f5bu, 0x386f6fu, 0x386f6fu, 0x386f7bu, 0x386f85u, 0x386f92u, 0x386f9du,
    0x386fa2u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::neg_headroom_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_flags_r || a == Access::params_3d_reload2_r ||
            a == Access::params_3d_reload3_r || a == Access::headroom_r) {
            this->gp[eax] = v;
        } else if (a == Access::params_3d_reload1_r) {
            this->gp[edi] = v;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog() {
        this->push(0x386eaeu, this->gp[ebx]);
        this->push(0x386eafu, this->gp[ebp]);
        this->gp[ebx] = this->gp[ecx];
        this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebp], 4);
        return this->gp[ebx];
    }
    bool test_mask32(std::uint32_t v, std::uint32_t mask) {
        this->flags.logic(v & mask, 4);
        return this->flags.zf;
    }
    bool test_mask8(std::uint32_t v, std::uint32_t mask) {
        this->flags.logic((v & 0xffu) & (mask & 0xffu), 1);
        return this->flags.zf;
    }
    bool test_zero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.zf;
    }
    std::uint32_t alloc_block(std::uint32_t p1, std::uint32_t p2, std::uint32_t p3,
                              std::uint32_t pc_call, std::uint32_t pc_ret, std::uint32_t size) {
        this->push(p1, 1u);
        this->push(p2, size);
        this->push(p3, logic::kAllocTagDsda);
        this->call_routed(route, pc_call, pc_ret, logic::kAllocTrackedTarget);
        return this->gp[eax];
    }
    bool ptr_to_hresult_ebp(std::uint32_t p) {
        this->gp[ebp] = p;
        this->gp[ebp] = this->flags.minus(0u, this->gp[ebp], 4);
        this->gp[ebp] = this->flags.borrow(this->gp[ebp], this->gp[ebp], 4);
        this->gp[ebp] = this->flags.logic(this->gp[ebp] & 0x7ff8fff2u, 4);
        this->gp[ebp] = this->flags.plus(this->gp[ebp], 0x8007000eu, 4);
        return this->flags.sf;
    }
    std::uint32_t ptr_to_hresult_eax(std::uint32_t p) {
        this->gp[eax] = p;
        this->gp[eax] = this->flags.minus(0u, this->gp[eax], 4);
        this->gp[eax] = this->flags.borrow(this->gp[eax], this->gp[eax], 4);
        this->gp[eax] = this->flags.logic(this->gp[eax] & 0x7ff8fff2u, 4);
        this->gp[eax] = this->flags.plus(this->gp[eax], 0x8007000eu, 4);
        return this->gp[eax];
    }
    std::uint32_t or8_bit1(std::uint32_t v) { return this->flags.logic((v & 0xffu) | 1u, 1); }
    void set_ebp(std::uint32_t v) { this->gp[ebp] = v; }
    bool hresult_failed() {
        this->flags.logic(this->gp[ebp] & this->gp[ebp], 4);
        return this->flags.sf != this->flags.of;
    }
    void rep_movsd(std::uint32_t pc) {
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 4294967292u : 4u;
        while (this->gp[ecx]) {
            const auto x = this->read(pc, this->gp[esi], 4);
            this->store(pc, this->gp[edi], 4, x);
            this->gp[esi] += delta;
            this->gp[edi] += delta;
            --this->gp[ecx];
        }
    }
    void copy_3d_block1(std::uint32_t dst, std::uint32_t src, std::uint32_t count) {
        this->push(0x386f04u, this->gp[esi]);
        this->push(0x386f05u, this->gp[edi]);
        this->push(0x386f06u, count);
        this->gp[ecx] = this->pop(0x386f08u);
        this->gp[edi] = dst;
        this->gp[esi] = src;
        rep_movsd(0x386f11u);
    }
    void copy_3d_block2(std::uint32_t p3d, std::uint32_t src, std::uint32_t count) {
        this->push(0x386f19u, count);
        this->gp[ecx] = this->pop(0x386f1bu);
        this->gp[edi] = this->flags.plus(p3d, 0x80u, 4);
        this->gp[esi] = src;
        rep_movsd(0x386f27u);
    }
    void pop_edi_before_dirty2() { this->gp[edi] = this->pop(0x386f3bu); }
    void pop_esi_after_dirty2() { this->gp[esi] = this->pop(0x386f43u); }
    void clear_eax() { this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4); }
    void push_auto_bins_flag(std::uint32_t voice, std::uint32_t mixbins_arg) {
        this->flags.minus(mixbins_arg, this->gp[eax], 4);
        this->gp[ecx] = voice;
        set_low_byte(this->gp[eax], this->flags.zf ? 1u : 0u);
        this->push(0x386f84u, this->gp[eax]);
    }
    std::uint32_t call_set_format(std::uint32_t fmt_arg) {
        this->push(0x386f85u, fmt_arg);
        this->call_routed(route, 0x386f89u, 0x386f8eu, logic::kSetFormatTarget);
        return this->gp[eax];
    }
    void call_set_mix_bins(std::uint32_t voice, std::uint32_t mb_arg) {
        this->push(0x386f92u, mb_arg);
        this->gp[ecx] = voice;
        this->call_routed(route, 0x386f98u, 0x386f9du, logic::kSetMixBinsTarget);
    }
    std::uint32_t negate32(std::uint32_t v) {
        this->gp[eax] = this->flags.minus(0u, v, 4);
        return this->gp[eax];
    }
    void finish() {
        this->gp[eax] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x386fa7u);
        this->gp[ebx] = this->pop(0x386fa8u);
        this->ret(0x386fa9u, 12u);
        this->publish(0x386fa9u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_init_voice_settings::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x386eaau, 0x386fa9u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_init_voice_settings_detail
