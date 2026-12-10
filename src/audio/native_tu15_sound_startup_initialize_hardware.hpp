#pragma once
// Boundary adapter for sound hardware startup initializer, 224EC0
// (native_tu15_sound_startup_initialize_hardware_systems.hpp).
// ABI: stdcall [esp+4] = SoundStartupConfig* -> AL = 1 on success else 0, RET 4.
// Direct children: 1972C0, 12EB50, 1973E0, 227EA0, 2254F0.
// HALO2_REFERENCE_SOUND_STARTUP_INITIALIZE_HARDWARE=1 restores the translated body.
// HALO2_VERIFY_SOUND_STARTUP_INITIALIZE_HARDWARE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_startup_initialize_hardware_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_sound_startup_initialize_hardware_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_startup_initialize_hardware;
using Access = logic::sound_startup_initialize_hardware::Access;
using Outcome = logic::sound_startup_initialize_hardware::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_STARTUP_INITIALIZE_HARDWARE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_STARTUP_INITIALIZE_HARDWARE"); return v; }
enum Branch : unsigned {
    early_dsound_failed,
    dsp_load_failed,
    substep_failed_shutdown,
    initialized_ok,
    branch_count,
};
static_assert(unsigned(Outcome::initialized_ok) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound startup initialize hardware"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x224ec6u, 0x224eccu, 0x224ee9u, 0x224efdu, 0x224f11u, 0x224f15u, 0x224f1bu,
    0x224f33u, 0x224f3eu, 0x224f53u, 0x224f59u, 0x224f73u, 0x224f79u, 0x224f8fu, 0x224f94u,
    0x224fadu, 0x224fceu, 0x224fd4u, 0x224fe0u, 0x224fe6u, 0x224ffau, 0x225000u, 0x225014u, 0x225019u,
    0x22502du, 0x22503eu, 0x225040u, 0x225042u, 0x225045u, 0x225048u, 0x22504cu, 0x225051u,
    0x225055u, 0x225057u, 0x22505bu, 0x22505eu, 0x225061u, 0x22506au, 0x22506eu, 0x225079u,
    0x225082u, 0x22509bu, 0x2250a0u, 0x2250a6u, 0x2250acu, 0x2250b6u, 0x225097u,
    0x2250bcu, 0x2250c0u, 0x2250c9u, 0x2250cdu, 0x2250d0u, 0x2250d0u, 0x2250d4u,
    0x2250e0u, 0x2250ebu, 0x2250fcu, 0x225101u, 0x225108u, 0x22510du,
    0x225118u, 0x22511cu, 0x22512bu,
    0x225131u, 0x225138u, 0x225140u, 0x225144u, 0x22514cu, 0x225150u, 0x225157u,
    0x22516cu, 0x225171u, 0x225178u, 0x22517du, 0x225186u,
    0x225191u, 0x22519du, 0x2251a3u, 0x2251a9u, 0x2251afu, 0x2251b5u, 0x2251bbu, 0x2251c5u, 0x2251cbu,
    0x2251d1u, 0x2251dbu, 0x2251e5u,
    0x2251f4u, 0x2251fau, 0x2251feu, 0x225202u, 0x225206u, 0x22520au, 0x22521bu, 0x225222u,
    0x225227u, 0x22522fu, 0x225237u, 0x225244u,
    0x225252u, 0x22525au, 0x22525eu, 0x225262u, 0x225266u, 0x22526cu, 0x225271u, 0x225275u,
    0x225281u, 0x225289u, 0x225291u, 0x22529eu, 0x2252adu, 0x2252bcu, 0x2252cau,
    0x2252deu, 0x2252eau, 0x2252ecu, 0x2252efu, 0x2252f6u, 0x2252feu, 0x225312u, 0x225317u,
    0x225319u, 0x22531eu, 0x225324u, 0x225328u, 0x225330u,
    0x225337u, 0x22533fu, 0x225347u, 0x22534fu, 0x225357u, 0x22535fu, 0x225367u, 0x22536fu,
    0x225377u, 0x22537fu, 0x225387u, 0x22538fu,
    0x2253a4u, 0x2253a9u, 0x2253aeu, 0x2253b2u, 0x2253b6u, 0x2253bau, 0x2253beu, 0x2253c6u,
    0x2253cfu, 0x2253d7u, 0x2253dfu, 0x2253e3u, 0x2253f4u, 0x2253feu,
    0x22540au, 0x22540eu, 0x225416u, 0x22541au, 0x225422u, 0x22542bu,
    0x225452u, 0x22546au, 0x22546fu,
    0x225481u, 0x225489u, 0x22548fu, 0x225497u, 0x22549fu, 0x2254a7u, 0x2254b2u, 0x2254bcu,
    0x2254c9u, 0x2254d8u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::success_fail_reload_read) + 1u);

struct AllocResult { std::uint32_t aligned_ptr, delta, new_off; };
struct PoolDeltas { std::uint32_t start_delta, end_delta; };
struct PoolEndStep { std::uint32_t end_off; std::uint16_t end_val; bool more; };
struct ReverbSlots { std::uint32_t pri_slot, sec_slot; };
struct SmMixbinPtrs { std::uint32_t pair_ptr, desc_ptr; };

template<class State, class Route, class LoadDsp, class AllocMix, class BindDsp, class AllocSil, class Shutdown>
struct Adapter : Port<State> {
    Route &route;
    LoadDsp &load_dsp_child;
    AllocMix &alloc_mix_child;
    BindDsp &bind_dsp_child;
    AllocSil &alloc_sil_child;
    Shutdown &shutdown_child;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r,
            LoadDsp &ld, AllocMix &am, BindDsp &bd, AllocSil &as, Shutdown &sh)
        : Port<State>(s, c, t, {}), route(r), load_dsp_child(ld), alloc_mix_child(am),
          bind_dsp_child(bd), alloc_sil_child(as), shutdown_child(sh) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }
    std::uint32_t edi_val() const { return this->gp[edi]; }
    std::uint32_t ebp_val() const { return this->gp[ebp]; }
    std::uint32_t step4() const { return (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u; }

    void sub_frame(std::uint32_t frame) {
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
    }
    AllocResult push_saved_and_compute_alloc(std::uint32_t base, std::uint32_t cur_off,
                                             std::uint32_t pad, std::uint32_t mask, std::uint32_t sz) {
        this->push(0x224ed1u, this->gp[ebx]);
        this->gp[ecx] = base + cur_off;
        this->push(0x224ed5u, this->gp[ebp]);
        this->push(0x224ed6u, this->gp[esi]);
        this->gp[esi] = this->gp[ecx] + pad;
        this->gp[esi] = this->flags.logic(this->gp[esi] & mask, 4);
        this->gp[eax] = this->gp[esi];
        this->gp[eax] = this->flags.minus(this->gp[eax], this->gp[ecx], 4);
        this->gp[eax] = this->flags.plus(this->gp[eax], sz, 4);
        this->push(0x224ee6u, this->gp[edi]);
        this->gp[edx] = this->flags.plus(this->gp[edx], this->gp[eax], 4);
        return {this->gp[esi], this->gp[eax], this->gp[edx]};
    }
    void prepare_log_call(std::uint32_t arena_name, std::uint32_t tag) {
        this->push(0x224eedu, arena_name);
        this->gp[edi] = tag;
        this->gp[eax] = this->gp[esp] + 0x18u;
        const std::uint8_t bl = std::uint8_t(this->gp[ebx] & 0xffu);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (this->flags.logic(bl ^ bl, 1) & 0xffu);
    }
    void call_log_alloc(std::uint32_t target) {
        this->call_routed(route, 0x224f03u, 0x224f08u, target);
    }
    void prepare_hw_zero_fill(std::uint32_t dst, std::uint32_t dwords) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[edi] = dst;
        this->gp[ecx] = dwords;
    }
    void step_stosd() {
        this->gp[edi] += step4();
        --this->gp[ecx];
    }
    void zero_ebp() {
        this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebp], 4);
    }
    bool call_create_dsound(std::uint32_t hw, std::uint32_t ds_off, std::uint32_t target) {
        this->push(0x224f1du, this->gp[ebp]);
        this->gp[esi] = this->flags.plus(hw, ds_off, 4);
        this->push(0x224f24u, this->gp[esi]);
        this->push(0x224f25u, this->gp[ebp]);
        this->call_routed(route, 0x224f26u, 0x224f2bu, target);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->flags.sf == this->flags.of;
    }
    bool call_get_caps(std::uint32_t caps_ptr, std::uint32_t ds, std::uint32_t target) {
        this->gp[ecx] = caps_ptr;
        this->push(0x224f44u, this->gp[ecx]);
        this->push(0x224f45u, ds);
        this->call_routed(route, 0x224f46u, 0x224f4bu, target);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->flags.sf == this->flags.of;
    }
    bool call_set_dist_factor(std::uint32_t ds, std::uint32_t bits, std::uint32_t target) {
        this->push(0x224f5fu, this->gp[ebp]);
        this->push(0x224f60u, bits);
        this->push(0x224f65u, ds);
        this->call_routed(route, 0x224f66u, 0x224f6bu, target);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->flags.sf == this->flags.of;
    }
    bool call_set_rolloff(std::uint32_t ds, std::uint32_t target) {
        this->push(0x224f7fu, this->gp[ebp]);
        this->push(0x224f80u, this->gp[ebp]);
        this->push(0x224f81u, ds);
        this->call_routed(route, 0x224f82u, 0x224f87u, target);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->flags.sf == this->flags.of;
    }
    bool call_get_speaker_cfg(std::uint32_t ds, std::uint32_t target) {
        this->gp[ecx] = this->gp[esp] + 0x14u;
        this->push(0x224f9eu, this->gp[ecx]);
        this->push(0x224f9fu, ds);
        this->call_routed(route, 0x224fa0u, 0x224fa5u, target);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->flags.sf == this->flags.of;
    }
    std::uint8_t decode_surround(std::uint32_t spk) {
        this->gp[edx] = spk;
        this->gp[edx] = this->flags.logic(this->gp[edx] & 0xffffu, 4);
        this->flags.minus(this->gp[edx], 2u, 4);
        if (this->flags.zf) {
            this->flags.logic(spk & 0x10000u, 4);
            if (!this->flags.zf) {
                this->gp[eax] = 1u;
                return 1u;
            }
        }
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        return 0u;
    }
    void init_headroom_loop() {
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
    }
    bool call_set_headroom_step(std::uint32_t ds, std::uint32_t target) {
        this->push(0x224fecu, this->gp[ebp]);
        this->push(0x224fedu, this->gp[esi]);
        this->push(0x224feeu, ds);
        this->call_routed(route, 0x224fefu, 0x224ff4u, target);
        this->gp[esi] = this->flags.increment(this->gp[esi], 4, false);
        this->flags.minus(this->gp[esi], 0x1fu, 4);
        return this->flags.zf || (this->flags.sf != this->flags.of);
    }
    void call_i3dl2_and_commit(std::uint32_t ds, std::uint32_t t1, std::uint32_t t2) {
        this->push(0x225006u, 1u);
        this->push(0x225008u, this->gp[ebp]);
        this->push(0x225009u, ds);
        this->call_routed(route, 0x22500au, 0x22500fu, t1);
        this->call_routed(route, 0x22500fu, 0x225014u, t2);
    }
    bool call_load_dsp_image(std::uint32_t ds, std::uint32_t target) {
        this->push(0x22501fu, ds);
        this->call(0x225020u, 0x225025u, target, load_dsp_child);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    void prepare_listener_zero_fill(std::uint32_t dwords) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = dwords;
        this->gp[edi] = this->gp[esp] + 0x58u;
    }
    void push_listener_ptr() {
        this->gp[ecx] = this->gp[esp] + 0x58u;
        this->push(0x225069u, this->gp[ecx]);
    }
    void call_set_listener(std::uint32_t target) {
        this->call_routed(route, 0x225072u, 0x225077u, target);
    }
    void set_bl_one() {
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | 1u;
    }
    void call_alloc_mix_state(std::uint32_t target) {
        this->call(0x22507du, 0x225082u, target, alloc_mix_child);
    }
    PoolDeltas compute_pool_deltas(std::uint32_t cfg, std::uint32_t start_off, std::uint32_t end_off) {
        this->gp[edx] = start_off;
        this->gp[edx] = this->flags.minus(this->gp[edx], cfg, 4);
        this->gp[eax] = end_off;
        this->gp[eax] = this->flags.minus(this->gp[eax], cfg, 4);
        return {this->gp[edx], this->gp[eax]};
    }
    std::uint32_t prep_pool_start_store(std::uint32_t start_delta, std::uint32_t cfg_cursor, std::uint16_t vc) {
        this->gp[edx] = this->flags.plus(start_delta, cfg_cursor, 4);
        this->gp[edi] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(vc)));
        return this->gp[edx];
    }
    std::uint16_t add16(std::uint16_t a, std::uint16_t b) {
        return std::uint16_t(this->flags.plus(a, b, 2));
    }
    bool zero_edi_and_test_bl() {
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        return test_bl();
    }
    bool check_edi_lt_sext16(std::uint16_t lim16) {
        this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(lim16)));
        this->flags.minus(this->gp[edi], this->gp[ecx], 4);
        return this->flags.sf != this->flags.of;
    }
    bool test_bl() {
        const std::uint8_t bl = std::uint8_t(this->gp[ebx] & 0xffu);
        this->flags.logic(bl & bl, 1);
        return !this->flags.zf;
    }
    bool call_init_voice(std::uint32_t base_idx, std::uint32_t target) {
        this->gp[eax] = this->gp[edi] + base_idx;
        this->push(0x2250f2u, this->gp[eax]);
        this->gp[ebx] = this->gp[ebp];
        this->call_routed(route, 0x2250f5u, 0x2250fau, target);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    bool inc_edi_and_continue_bl(std::uint8_t cur_ok) {
        this->gp[edi] = this->flags.increment(this->gp[edi], 4, false);
        this->flags.logic(cur_ok & cur_ok, 1);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | cur_ok;
        return !this->flags.zf;
    }
    PoolEndStep advance_pool_loop(std::uint16_t vc, std::uint32_t end_delta, std::uint32_t &cfg_cursor) {
        this->gp[edx] = this->flags.plus(end_delta, cfg_cursor, 4);
        const std::uint16_t end_v = std::uint16_t(this->flags.increment(vc, 2, true));
        this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | end_v;
        this->gp[ebp] = this->flags.increment(this->gp[ebp], 4, false);
        this->gp[esi] = this->flags.plus(this->gp[esi], 2u, 4);
        cfg_cursor = this->gp[esi];
        this->flags.minus(this->gp[ebp], 3u, 4);
        return {this->gp[edx], end_v, this->flags.sf != this->flags.of};
    }
    bool zero_esi_and_test_bl() {
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
        return test_bl();
    }
    bool check_esi_lt_sext16(std::uint16_t lim16) {
        this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(lim16)));
        this->flags.minus(this->gp[esi], this->gp[ecx], 4);
        return this->flags.sf != this->flags.of;
    }
    bool call_init_mixbin(std::uint32_t target) {
        this->gp[eax] = this->gp[esi];
        this->call_routed(route, 0x225165u, 0x22516au, target);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    bool inc_esi_and_continue(std::uint8_t cur_ok) {
        this->gp[esi] = this->flags.increment(this->gp[esi], 4, false);
        this->flags.logic(cur_ok & cur_ok, 1);
        return !this->flags.zf;
    }
    void call_bind_dsp_mixbins(std::uint32_t, std::uint32_t target) {
        this->call(0x22518cu, 0x225191u, target, bind_dsp_child);
    }
    void prep_reverb_consts() {
        this->gp[ecx] = 0xc0c0a8c1u;
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
    }
    std::uint32_t init_reverb_loop() {
        this->gp[esi] = 0x2a64u;
        return this->gp[esi];
    }
    void zero_edx() { this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4); }
    void zero_eax() { this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4); }
    void zero_ecx() { this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4); }
    ReverbSlots prep_rpri_args(std::uint32_t hw, std::uint32_t rev_off) {
        this->push(0x22520eu, this->gp[edx]);
        this->gp[ebx] = hw + rev_off - 0xcu;
        this->push(0x225213u, this->gp[ebx]);
        this->gp[ecx] = this->gp[esp] + 0x30u;
        this->gp[edi] = hw + rev_off;
        return {this->gp[ebx], this->gp[edi]};
    }
    void push_rpri_desc_ptr() { this->push(0x225221u, this->gp[ecx]); }
    void push_rpri_ds(std::uint32_t ds) { this->push(0x225226u, ds); }
    bool call_create_rpri(std::uint32_t target) {
        this->call_routed(route, 0x22523bu, 0x225240u, target);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->flags.sf == this->flags.of;
    }
    void call_play_rpri(std::uint32_t buf, std::uint32_t target) {
        this->push(0x225246u, 0u);
        this->push(0x225248u, 0u);
        this->push(0x22524au, 0u);
        this->push(0x22524cu, buf);
        this->call_routed(route, 0x22524du, 0x225252u, target);
    }
    void push0_rsec() { this->push(0x22526au, 0u); }
    void push_rsec_slot(std::uint32_t slot) { this->push(0x225270u, slot); }
    void push_rsec_desc_and_ds(std::uint32_t ds) {
        this->gp[edx] = this->gp[esp] + 0x48u;
        this->push(0x22527fu, this->gp[edx]);
        this->push(0x225280u, ds);
    }
    bool call_create_rsec(std::uint32_t target) {
        this->call_routed(route, 0x225295u, 0x22529au, target);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->flags.sf == this->flags.of;
    }
    void call_rsec_mindist(std::uint32_t buf, std::uint32_t target) {
        this->push(0x2252a0u, 1u);
        this->push(0x2252a2u, 0x7f7fffffu);
        this->push(0x2252a7u, buf);
        this->call_routed(route, 0x2252a8u, 0x2252adu, target);
    }
    void call_rsec_maxdist(std::uint32_t buf, std::uint32_t target) {
        this->push(0x2252afu, 1u);
        this->push(0x2252b1u, 0x7f7fffffu);
        this->push(0x2252b6u, buf);
        this->call_routed(route, 0x2252b7u, 0x2252bcu, target);
    }
    void call_play_rsec(std::uint32_t buf, std::uint32_t target) {
        this->push(0x2252beu, 0u);
        this->push(0x2252c0u, 0u);
        this->push(0x2252c2u, 0u);
        this->push(0x2252c4u, buf);
        this->call_routed(route, 0x2252c5u, 0x2252cau, target);
    }
    bool advance_reverb_loop(std::uint32_t &rev_off) {
        this->gp[esi] = this->flags.plus(this->gp[esi], 4u, 4);
        rev_off = this->gp[esi];
        this->flags.minus(this->gp[esi], 0x2a70u, 4);
        return this->flags.sf != this->flags.of;
    }
    bool is_nonzero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    void set_eax(std::uint32_t v) { this->gp[eax] = v; }
    void set_ecx(std::uint32_t v) { this->gp[ecx] = v; }
    void call_old_hook_release(std::uint32_t fn) {
        this->call_routed(route, 0x2252ecu, 0x2252efu, fn);
    }
    void push_hook_fn0_args(std::uint8_t, std::uint32_t hw) {
        this->push(0x225304u, this->gp[edx]);
        this->gp[edx] = hw + 0x2a4cu;
        this->gp[eax] = this->flags.plus(hw, 0x2a0cu, 4);
        this->push(0x225310u, this->gp[edx]);
        this->push(0x225311u, this->gp[eax]);
    }
    void call_new_hook_fn0(std::uint32_t fn) {
        this->call_routed(route, 0x225317u, 0x225319u, fn);
    }
    void push_hook_fn8_args(std::uint8_t, std::uint32_t cfg) {
        this->push(0x22532au, this->gp[eax]);
        this->push(0x22532bu, cfg);
    }
    void call_new_hook_fn8(std::uint32_t fn) {
        this->call_routed(route, 0x225330u, 0x225333u, fn);
    }
    void init_submix_stack_base() {
        this->gp[ebp] = this->gp[esp] + 0x58u;
    }
    std::uint32_t init_submix_outer() {
        this->gp[ebp] = this->flags.minus(this->gp[ebp], 0x2a70u, 4);
        this->gp[edi] = 0x2a70u;
        return this->gp[edi];
    }
    std::uint32_t init_submix_inner() {
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        return this->gp[ebx];
    }
    std::uint32_t push0_and_set_sm_slot(std::uint32_t hw, std::uint32_t sm_off) {
        this->push(0x2253c2u, this->gp[ecx]);
        this->gp[esi] = hw + sm_off;
        return this->gp[esi];
    }
    void push_sm_slot_and_desc_ptr(std::uint32_t sm_slot) {
        this->push(0x2253cau, sm_slot);
        this->gp[ecx] = this->gp[esp] + 0x48u;
    }
    bool call_create_submix(std::uint32_t ds, std::uint32_t target) {
        this->push(0x2253e9u, this->gp[ecx]);
        this->push(0x2253eau, ds);
        this->call_routed(route, 0x2253ebu, 0x2253f0u, target);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->flags.sf == this->flags.of;
    }
    void call_sm_set_vol(std::uint32_t buf, std::uint32_t target) {
        this->push(0x2253f6u, 0u);
        this->push(0x2253f8u, buf);
        this->call_routed(route, 0x2253f9u, 0x2253feu, target);
    }
    SmMixbinPtrs prep_sm_mixbin_ptrs() {
        this->gp[ecx] = this->gp[esp] + 0x20u;
        this->gp[edx] = this->gp[esp] + 0x18u;
        return {this->gp[ecx], this->gp[edx]};
    }
    void call_sm_set_mixbins(std::uint32_t desc_ptr, std::uint32_t buf, std::uint32_t target) {
        this->push(0x225424u, desc_ptr);
        this->push(0x225425u, buf);
        this->call_routed(route, 0x225426u, 0x22542bu, target);
    }
    void call_play_submix(std::uint32_t buf, std::uint32_t target) {
        this->push(0x22542du, 0u);
        this->push(0x22542fu, 0u);
        this->push(0x225431u, 0u);
        this->push(0x225433u, buf);
        this->call_routed(route, 0x225434u, 0x225439u, target);
    }
    bool advance_submix_inner(std::uint32_t &sm_inner, std::uint32_t &sm_off) {
        this->gp[ebx] = this->flags.increment(this->gp[ebx], 4, false);
        sm_inner = this->gp[ebx];
        this->gp[edi] = this->flags.plus(this->gp[edi], 4u, 4);
        sm_off = this->gp[edi];
        this->flags.minus(this->gp[ebx], 4u, 4);
        return this->flags.sf != this->flags.of;
    }
    bool more_submix_outer(std::uint32_t sm_off) {
        this->flags.minus(sm_off, 0x2a90u, 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t init_silence_loop() {
        this->gp[esi] = 0x2a98u;
        return this->gp[esi];
    }
    void call_alloc_silence(std::uint32_t hw, std::uint32_t sil_off, std::uint32_t target) {
        this->gp[edx] = hw + sil_off - 8u;
        this->push(0x225464u, this->gp[edx]);
        this->call(0x225465u, 0x22546au, target, alloc_sil_child);
    }
    bool advance_silence_loop(std::uint32_t &sil_off) {
        this->gp[esi] = this->flags.plus(this->gp[esi], 4u, 4);
        sil_off = this->gp[esi];
        this->flags.minus(this->gp[esi], 0x2aa0u, 4);
        return this->flags.sf != this->flags.of;
    }
    void load_xmm0_scalar(std::uint32_t bits) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(bits));
    }
    bool test_cl(std::uint8_t cl) {
        this->flags.logic(cl & cl, 1);
        return !this->flags.zf;
    }
    void zero_xmm0() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
    }
    void pop_edi_esi_ebp_ok() {
        this->gp[edi] = this->pop(0x2254c6u);
        this->gp[esi] = this->pop(0x2254c7u);
        this->gp[ebp] = this->pop(0x2254c8u);
    }
    void finish_ok(std::uint32_t frame, std::uint32_t pop_bytes) {
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (this->gp[ecx] & 0xffu);
        this->gp[ebx] = this->pop(0x2254ceu);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x2254d5u, pop_bytes);
        this->publish(0x2254d5u);
    }
    void call_shutdown_and_finish(std::uint32_t target, std::uint32_t frame, std::uint32_t pop_bytes) {
        this->call(0x2254dcu, 0x2254e1u, target, shutdown_child);
        this->gp[edi] = this->pop(0x2254e1u);
        this->gp[esi] = this->pop(0x2254e2u);
        this->gp[ebp] = this->pop(0x2254e3u);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (this->gp[ebx] & 0xffu);
        this->gp[ebx] = this->pop(0x2254e6u);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x2254edu, pop_bytes);
        this->publish(0x2254edu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case arena_offset_read:
        case hw_roll_read:
        case hw_headroom_read:
        case ds_i3dl2_read:
        case listener_pos_ptr_read:
        case lpos_2_read:
        case lfwd_1_read:
        case pool_start_delta_reload_read:
        case pool_cnt_add_read:
        case pool_base_idx_read:
        case pool_end_delta_read:
        case arg_cfg_mb_loop_read:
        case rpri_buf_play_read:
        case rsec_buf_play_read:
        case mixer_hook_old_vtbl_read:
        case mixer_hook_vtbl2_read:
        case submix_id_stack_read:
        case sm_buf_vol_read:
            if (a == pool_cnt_add_read) this->gp[edx] = (this->gp[edx] & ~0xffffu) | (v & 0xffffu);
            else this->gp[edx] = v;
            break;
        case arena_base_read:
        case hw_caps_read:
        case ds_caps_read:
        case ds_dist_read:
        case ds_roll_read:
        case hw_spk_read:
        case ds_spk_read:
        case spk_cfg_stack_read:
        case ds_headroom_read:
        case hw_dsp_read:
        case lpos_0_read:
        case listener_fwd_ptr_read:
        case lfwd_2_read:
        case hw_pool_init_read:
        case hw_after_voice_read:
        case hw_after_mb_read:
        case hw_reverb_read:
        case ds_rpri_read:
        case ds_rsec_read:
        case rsec_buf_mindist_read:
        case hw_reverb_next_read:
        case hw_after_old_rel_read:
        case mixer_hook_new_vtbl_read:
        case hw_after_fn0_read:
        case hw_surround_hook2_read:
        case hw_submix_read:
        case ds_submix_read:
        case sm_tgt_stack_read:
        case sm_buf_mix_read:
        case hw_silence_init_read:
        case hw_silence_loop_read:
            this->gp[eax] = v;
            break;
        case hw_dist_read:
        case hw_surround_read:
        case hw_i3dl2_read:
        case ds_dsp_read:
        case lpos_1_read:
        case lfwd_0_read:
        case pool_vc_start_read:
        case pool_cnt_loop_read:
        case success_voice_read:
        case pool_vc_end_read:
        case arg_cfg_mb_read:
        case cfg_mb_count_read:
        case cfg_mb_count_loop_read:
        case success_mb_read:
        case hw_rsec_read:
        case rsec_buf_maxdist_read:
        case mixer_hook_old_read:
        case mixer_hook_ptr_reload_read:
        case sm_buf_play_read:
        case success_final_read:
            if (a == pool_vc_start_read || a == pool_vc_end_read || a == cfg_mb_count_read)
                this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | (v & 0xffffu);
            else if (a == success_voice_read || a == success_mb_read || a == success_final_read)
                this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu);
            else if (a != pool_cnt_loop_read && a != cfg_mb_count_loop_read)
                this->gp[ecx] = v;
            break;
        case arg_cfg_read: this->gp[esi] = v; break;
        case ds_bind_dsp_read: this->gp[edi] = v; break;
        case reverb_id_loop_read: this->gp[ebp] = v; break;
        case success_mb_reload_read:
        case success_fail_reload_read:
            this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (v & 0xffu);
            break;
        case hw_surround_hook0_read:
            this->gp[edx] = (this->gp[edx] & ~0xffu) | (v & 0xffu);
            break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_startup_initialize_hardware::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class LoadDsp, class AllocMix, class BindDsp, class AllocSil, class Shutdown>
bool bridge(State &s, Reference reference, Route route,
            LoadDsp load_dsp, AllocMix alloc_mix, BindDsp bind_dsp, AllocSil alloc_sil, Shutdown shutdown) {
    return run_owner(s, 0x224ec0u, 0x2254edu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, LoadDsp, AllocMix, BindDsp, AllocSil, Shutdown>(
                v, c, t, route, load_dsp, alloc_mix, bind_dsp, alloc_sil, shutdown);
        });
}
} // namespace halo2::native_sound_startup_initialize_hardware_detail
