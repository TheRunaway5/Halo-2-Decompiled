#pragma once
// Boundary adapter for AC97 DSP engine initialization, 38E2E0
// (native_tu15_sound_ac97_init_dsp_engine_systems.hpp).
// ABI: thiscall(ecx=engine) -> hresult, direct children 38F5E2/38F6F4/38F66A/38F692/38851E/38F5EF, RET 0.
// HALO2_REFERENCE_SOUND_AC97_INIT_DSP_ENGINE=1 restores translated body.
// HALO2_VERIFY_SOUND_AC97_INIT_DSP_ENGINE=1 verifies against reference.
#include "audio/native_tu15_sound_ac97_init_dsp_engine_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_init_dsp_engine_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_init_dsp_engine;
using Access = logic::sound_ac97_init_dsp_engine::Access;
using Outcome = logic::sound_ac97_init_dsp_engine::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_INIT_DSP_ENGINE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_INIT_DSP_ENGINE"); return v; }
enum Branch : unsigned {
    existing_mgr_zero_regions, alloc_failed,
    new_mgr_speaker_skipped_mode2, new_mgr_speaker_skipped_bit16,
    new_mgr_speaker_configured_mono, new_mgr_speaker_configured_stereo,
    branch_count,
};
static_assert(unsigned(Outcome::new_mgr_speaker_configured_stereo) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 init DSP engine"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38e2f1u, 0x38e2f6u, 0x38e2fdu, 0x38e302u,
    0x38e335u, 0x38e338u, 0x38e33du,
    0x38e347u, 0x38e34cu, 0x38e351u, 0x38e357u,
    0x38e35du, 0x38e366u, 0x38e36bu, 0x38e370u,
    0x38e373u, 0x38e380u,
    0x38e387u, 0x38e38du,
    0x38e392u, 0x38e395u,
    0x38e3a0u, 0x38e3a6u, 0x38e3a6u, 0x38e3acu, 0x38e3acu,
    0x38e3afu, 0x38e3b1u, 0x38e3bfu,
    0x38e3c6u, 0x38e3ccu, 0x38e3cfu, 0x38e3d3u,
    0x38e3d6u, 0x38e3d6u, 0x38e3d9u, 0x38e3e1u, 0x38e3e1u,
    0x38e3e6u, 0x38e3ebu,
    0x38e3f0u, 0x38e3feu, 0x38e40du,
    0x38e41cu, 0x38e436u,
    0x38e43eu, 0x38e441u, 0x38e444u, 0x38e455u,
    0x38e458u, 0x38e45bu, 0x38e462u, 0x38e46du, 0x38e477u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::reg_gp_start_w) + 1u);

template<class State, class Route, class CInit, class CLoad, class CMix, class CScratch, class CWrite, class CState>
struct Adapter : Port<State> {
    Route &route;
    CInit &c_init; CLoad &c_load; CMix &c_mix; CScratch &c_scratch; CWrite &c_write; CState &c_state;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r,
            CInit &ci, CLoad &cl, CMix &cm, CScratch &cs, CWrite &cw, CState &cst)
        : Port<State>(s, c, t, {}), route(r), c_init(ci), c_load(cl), c_mix(cm), c_scratch(cs), c_write(cw), c_state(cst) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t ebp() const { return this->gp[Register::ebp]; }
    std::uint32_t ebx_val() const { return this->gp[ebx]; }
    bool zf() const { return this->flags.zf; }

    std::uint32_t prolog() {
        this->push(0x38e2e0u, this->gp[Register::ebp]);
        this->gp[Register::ebp] = this->gp[esp];
        this->gp[esp] = this->flags.minus(this->gp[esp], 0x18u, 4);
        this->push(0x38e2e6u, this->gp[ebx]);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        this->push(0x38e2eau, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        return this->gp[esi];
    }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::scratch_phys_r: case Access::scratch_size_r: case Access::page_table_r:
        case Access::pidx_for_inner_r: case Access::pidx_for_reg_r: case Access::lpages_for_add_r:
        case Access::speaker_cfg_r: case Access::hr_final_r:
            this->gp[eax] = v; break;
        case Access::pt_for_inner_r: case Access::scratch_ram_r: case Access::region_size_inner_r:
            this->gp[ebx] = v; break;
        case Access::region_size_end_r: this->gp[edx] = v; break;
        case Access::mgr_mix_r: case Access::mgr_scratch_r: case Access::dev_write_r:
        case Access::mgr_state_r: case Access::speaker_cfg2_r:
            this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t after_mgr_check(std::uint32_t existing_mgr) {
        this->flags.minus(existing_mgr, this->gp[ebx], 4);
        this->push(0x38e2f9u, this->gp[edi]);
        set_low_byte(this->gp[ecx], this->flags.zf ? 1u : 0u);
        return this->gp[ecx];
    }
    bool test_is_new(std::uint32_t is_new) {
        this->flags.minus(is_new, this->gp[ebx], 4);
        return !this->flags.zf;
    }
    std::uint32_t alloc_mgr() {
        this->push(0x38e307u, this->gp[eax]);
        this->push(0x38e308u, 0xcu);
        this->push(0x38e30au, logic::kAllocTag);
        this->call_routed(route, 0x38e30fu, 0x38e314u, logic::kAllocTarget);
        return this->gp[eax];
    }
    bool check_alloc_nonnull(std::uint32_t raw) {
        this->flags.minus(raw, this->gp[ebx], 4);
        return !this->flags.zf;
    }
    std::uint32_t call_init_mgr(std::uint32_t raw) {
        this->gp[ecx] = raw;
        this->call(0x38e31au, 0x38e31fu, logic::kInitMgrTarget, c_init);
        return this->gp[eax];
    }
    std::uint32_t zero_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        return 0u;
    }
    std::uint32_t compute_hr(std::uint32_t mgr) {
        std::uint32_t d = mgr;
        d = this->flags.minus(0u, d, 4);
        d = this->flags.borrow(d, d, 4);
        d = this->flags.logic(d & 0x7ff8fff2u, 4);
        d = this->flags.plus(d, 0x8007000eu, 4);
        this->gp[edx] = d;
        return d;
    }
    bool hr_is_negative() const { return this->flags.sf; }
    void call_load_image(std::uint32_t mgr, std::uint32_t dev) {
        this->push(0x38e33du, dev);
        this->gp[ecx] = mgr;
        this->call(0x38e342u, 0x38e347u, logic::kLoadImageTarget, c_load);
    }
    std::uint32_t compute_scratch_limit(std::uint32_t ssz) {
        std::uint32_t v = this->flags.right(ssz, 0xcu, 4, false);
        v = this->flags.increment(v, 4, true);
        this->gp[eax] = v;
        return v;
    }
    void setup_region_loop() {
        this->gp[edi] = logic::kRegRegionBase;
        this->gp[ecx] = logic::kGlobalRegionSizes;
    }
    bool test_region_pages(std::uint32_t rsize) {
        this->flags.logic(rsize & 0xfffff000u, 4);
        return !this->flags.cf && !this->flags.zf;
    }
    std::uint32_t inner_init_off(std::uint32_t pidx) {
        this->gp[edx] = this->flags.shift(pidx, 0xcu, 4);
        return this->gp[edx];
    }
    std::uint32_t inner_init_pte(std::uint32_t pt_base, std::uint32_t pidx) {
        this->gp[eax] = pt_base + pidx * 8u;
        return this->gp[eax];
    }
    std::uint32_t zero_with_and(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    std::uint32_t add_ram_off(std::uint32_t ram, std::uint32_t off) {
        this->gp[ebx] = this->flags.plus(ram, off, 4);
        return this->gp[ebx];
    }
    std::uint32_t inc32(std::uint32_t v) { return this->flags.increment(v, 4, false); }
    std::uint32_t dec32(std::uint32_t v) { return this->flags.increment(v, 4, true); }
    std::uint32_t shr12_ebx(std::uint32_t rsz) {
        this->gp[ebx] = this->flags.right(rsz, 0xcu, 4, false);
        return this->gp[ebx];
    }
    std::uint32_t advance_off(std::uint32_t off) {
        this->gp[edx] = this->flags.plus(off, 0x1000u, 4);
        return this->gp[edx];
    }
    std::uint32_t advance_pte(std::uint32_t pte) {
        this->gp[eax] = this->flags.plus(pte, 8u, 4);
        return this->gp[eax];
    }
    bool cmp_below(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.cf;
    }
    void clear_ebx() { this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4); }
    std::uint32_t shl12_eax(std::uint32_t v) {
        this->gp[eax] = this->flags.shift(v, 0xcu, 4);
        return this->gp[eax];
    }
    std::uint32_t add_end_off(std::uint32_t rsz, std::uint32_t base_off) {
        this->gp[edx] = this->flags.plus(rsz, base_off, 4);
        return this->gp[edx];
    }
    std::uint32_t add_pidx(std::uint32_t old_pidx, std::uint32_t lpages) {
        return this->flags.plus(old_pidx, lpages, 4);
    }
    std::uint32_t advance_sz_ptr(std::uint32_t p) {
        this->gp[ecx] = this->flags.plus(p, 4u, 4);
        return this->gp[ecx];
    }
    std::uint32_t advance_reg_ptr(std::uint32_t p) {
        this->gp[edi] = this->flags.plus(p, 0x10u, 4);
        return this->gp[edi];
    }
    bool check_hr_negative(std::uint32_t hr) {
        this->flags.minus(hr, this->gp[ebx], 4);
        return this->flags.sf != this->flags.of;
    }
    bool check_nonzero_ebx(std::uint32_t v) {
        this->flags.minus(v, this->gp[ebx], 4);
        return !this->flags.zf;
    }
    void call_set_mix(std::uint32_t mgr) {
        this->gp[ecx] = mgr;
        this->push(0x38e3f3u, 0x2000u);
        this->push(0x38e3f8u, this->gp[ebx]);
        this->call(0x38e3f9u, 0x38e3feu, logic::kSetMixTarget, c_mix);
    }
    void call_set_scratch(std::uint32_t mgr) {
        this->gp[ecx] = mgr;
        this->push(0x38e401u, 0x4000u);
        this->push(0x38e406u, 1u);
        this->call(0x38e408u, 0x38e40du, logic::kSetScratchTarget, c_scratch);
    }
    void call_write_dsp(std::uint32_t dev) {
        this->gp[ecx] = dev;
        this->push(0x38e410u, 1u);
        this->push(0x38e412u, logic::kGlobalDspParams);
        this->call(0x38e417u, 0x38e41cu, logic::kWriteDspTarget, c_write);
    }
    bool speaker_is_mode2(std::uint32_t cfg) {
        this->gp[ecx] = cfg;
        this->gp[edi] = 0xffffu;
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & this->gp[edi], 4);
        this->flags.minus(this->gp[ecx], 2u, 4);
        return this->flags.zf;
    }
    bool speaker_has_bit16(std::uint32_t cfg) {
        this->flags.logic(cfg & 0x10000u, 4);
        return !this->flags.zf;
    }
    std::uint32_t call_get_state(std::uint32_t mgr) {
        this->gp[ecx] = mgr;
        this->call(0x38e439u, 0x38e43eu, logic::kGetStateTarget, c_state);
        return this->gp[eax];
    }
    std::uint32_t compute_speaker_mode(std::uint32_t cfg2) {
        this->gp[ecx] = this->flags.logic(cfg2 & this->gp[edi], 4);
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->flags.minus(this->gp[ecx], 1u, 4);
        set_low_byte(this->gp[edx], !this->flags.zf ? 1u : 0u);
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, false);
        return this->gp[edx];
    }
    void pop_edi() { this->gp[edi] = this->pop(0x38e461u); }
    void pop_esi() { this->gp[esi] = this->pop(0x38e46cu); }
    void finish() {
        this->gp[ebx] = this->pop(0x38e481u);
        this->gp[esp] = this->gp[Register::ebp];
        this->gp[Register::ebp] = this->pop(0x38e482u);
        this->ret(0x38e483u, 0u);
        this->publish(0x38e483u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::sound_ac97_init_dsp_engine::run(memory, *this)));
    }
};

template<class State, class Reference, class Route, class CInit, class CLoad, class CMix, class CScratch, class CWrite, class CState>
bool bridge(State &s, Reference reference, Route route,
            CInit c_init, CLoad c_load, CMix c_mix, CScratch c_scratch, CWrite c_write, CState c_state) {
    return run_owner(s, 0x38e2e0u, 0x38e483u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, CInit, CLoad, CMix, CScratch, CWrite, CState>(
                v, c, t, route, c_init, c_load, c_mix, c_scratch, c_write, c_state);
        });
}
} // namespace halo2::native_sound_ac97_init_dsp_engine_detail
