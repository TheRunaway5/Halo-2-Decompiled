#pragma once
// Boundary adapter for sound startup DSP image loader, 1972C0
// (native_tu15_sound_startup_load_dsp_image_systems.hpp).
// ABI: stdcall [esp+4] = dsound* -> AL = 1 on DSP load success else 0, RET 4.
// HALO2_REFERENCE_SOUND_STARTUP_LOAD_DSP_IMAGE=1 restores the translated body.
// HALO2_VERIFY_SOUND_STARTUP_LOAD_DSP_IMAGE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_startup_load_dsp_image_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_startup_load_dsp_image_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_startup_load_dsp_image;
using Access = logic::sound_startup_load_dsp_image::Access;
using Outcome = logic::sound_startup_load_dsp_image::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_STARTUP_LOAD_DSP_IMAGE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_STARTUP_LOAD_DSP_IMAGE"); return v; }
enum Branch : unsigned {
    section_missing,
    download_failed,
    loaded_and_queried,
    branch_count,
};
static_assert(unsigned(Outcome::loaded_and_queried) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound startup load DSP image"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1972c5u, 0x1972ddu, 0x1972e3u, 0x1972fcu, 0x19730eu,
    0x19731fu, 0x197321u, 0x197324u, 0x197327u, 0x19732au, 0x19732du, 0x197330u, 0x197333u,
    0x197339u, 0x19733eu, 0x19734eu, 0x197354u, 0x19735cu,
    0x19737fu, 0x197395u, 0x1973abu, 0x1973c0u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::dsp_state_q3_read) + 1u);

struct AllocResult {
    std::uint32_t aligned_ptr;
    std::uint32_t delta;
    std::uint32_t new_off;
};

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }

    void prologue(std::uint32_t frame) {
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
        this->push(0x1972c3u, this->gp[ebx]);
        this->push(0x1972c4u, this->gp[ebp]);
    }
    bool lock_dsp_section(std::uint32_t sec_name, std::uint32_t target) {
        this->push(0x1972c9u, sec_name);
        const std::uint8_t bl = std::uint8_t(this->gp[ebx] & 0xffu);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (this->flags.logic(bl ^ bl, 1) & 0xffu);
        this->call_routed(route, 0x1972d0u, 0x1972d5u, target);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return !this->flags.zf;
    }
    AllocResult compute_aligned_alloc(std::uint32_t base, std::uint32_t cur_off,
                                      std::uint32_t pad, std::uint32_t mask, std::uint32_t size) {
        this->gp[ecx] = base + cur_off;
        this->push(0x1972ebu, this->gp[esi]);
        this->gp[esi] = this->gp[ecx] + pad;
        this->gp[esi] = this->flags.logic(this->gp[esi] & mask, 4);
        this->gp[eax] = this->gp[esi];
        this->gp[eax] = this->flags.minus(this->gp[eax], this->gp[ecx], 4);
        this->gp[eax] = this->flags.plus(this->gp[eax], size, 4);
        this->push(0x1972f9u, this->gp[edi]);
        this->gp[edx] = this->flags.plus(this->gp[edx], this->gp[eax], 4);
        return {this->gp[esi], this->gp[eax], this->gp[edx]};
    }
    void prepare_log_call(std::uint32_t arena_name, std::uint32_t tag, std::uint32_t arg_off) {
        this->push(0x197300u, arena_name);
        this->gp[edi] = tag;
        this->gp[eax] = this->gp[esp] + arg_off;
    }
    void call_log_alloc(std::uint32_t target) {
        this->call_routed(route, 0x197314u, 0x197319u, target);
    }
    std::uint32_t prepare_init_slots(std::uint32_t base) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | 0xffffffffu, 4);
        this->gp[edx] = base + 4u;
        return this->gp[edx];
    }
    void clear_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }
    void push_dsp_ptr(std::uint32_t dsp_ptr) {
        this->push(0x19733du, dsp_ptr);
    }
    void prepare_download_args(std::uint32_t desc_off, std::uint32_t sec_name) {
        this->push(0x197342u, 1u);
        this->gp[eax] = this->gp[esp] + desc_off;
        this->push(0x197348u, this->gp[eax]);
        this->push(0x197349u, sec_name);
    }
    bool download_and_unlock(std::uint32_t dl_target, std::uint32_t sec_name, std::uint32_t unlock_target) {
        this->call_routed(route, 0x197364u, 0x197369u, dl_target);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        this->gp[edi] = this->pop(0x19736bu);
        this->gp[esi] = this->pop(0x19736cu);
        if (this->flags.sf == this->flags.of) {
            this->gp[ebx] = (this->gp[ebx] & ~0xffu) | 1u;
        }
        this->push(0x197371u, sec_name);
        this->call_routed(route, 0x197376u, 0x19737bu, unlock_target);
        const std::uint8_t bl = std::uint8_t(this->gp[ebx] & 0xffu);
        this->flags.logic(bl & bl, 1);
        return !this->flags.zf;
    }
    void query_effect_info(unsigned idx, std::uint32_t dsound, std::uint32_t st, std::uint32_t field_off,
                           std::uint32_t eff_idx, std::uint32_t flags_val, std::uint32_t sz, std::uint32_t target) {
        static constexpr std::uint32_t p_sz[4]{0x197385u, 0x19739bu, 0x1973b0u, 0x1973c6u};
        static constexpr std::uint32_t p_dst[4]{0x19738au, 0x1973a0u, 0x1973b5u, 0x1973cbu};
        static constexpr std::uint32_t p_fl[4]{0x19738bu, 0x1973a1u, 0x1973b6u, 0x1973ccu};
        static constexpr std::uint32_t p_ei[4]{0x19738du, 0x1973a3u, 0x1973b8u, 0x1973ceu};
        static constexpr std::uint32_t p_ds[4]{0x19738fu, 0x1973a5u, 0x1973bau, 0x1973d0u};
        static constexpr std::uint32_t p_cl[4]{0x197390u, 0x1973a6u, 0x1973bbu, 0x1973d1u};
        static constexpr std::uint32_t p_nx[4]{0x197395u, 0x1973abu, 0x1973c0u, 0x1973d6u};
        static constexpr unsigned reg_id[4]{ecx, edx, eax, ecx};
        this->push(p_sz[idx], sz);
        this->gp[reg_id[idx]] = this->flags.plus(st, field_off, 4);
        this->push(p_dst[idx], this->gp[reg_id[idx]]);
        this->push(p_fl[idx], flags_val);
        this->push(p_ei[idx], eff_idx);
        this->push(p_ds[idx], dsound);
        this->call_routed(route, p_cl[idx], p_nx[idx], target);
    }
    void finish(std::uint32_t frame, std::uint32_t pop_bytes) {
        this->gp[ebp] = this->pop(0x1973d6u);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (this->gp[ebx] & 0xffu);
        this->gp[ebx] = this->pop(0x1973d9u);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x1973ddu, pop_bytes);
        this->publish(0x1973ddu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case arg_dsound_read: this->gp[ebp] = v; break;
        case arena_offset_read:
        case dsp_state_q1_read: this->gp[edx] = v; break;
        case arena_base_read:
        case dsp_state_q2_read: this->gp[eax] = v; break;
        case dsp_state_q0_read:
        case dsp_state_q3_read: this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_startup_load_dsp_image::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1972c0u, 0x1973ddu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_startup_load_dsp_image_detail
