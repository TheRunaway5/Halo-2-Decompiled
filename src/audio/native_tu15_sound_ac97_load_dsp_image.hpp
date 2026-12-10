#pragma once
// Boundary adapter for AC97 GP DSP image loader, 38F6F4
// (native_tu15_sound_ac97_load_dsp_image_systems.hpp).
// ABI: thiscall(ecx=mgr, dsp_device) -> void, shifted frame ebp=esp-0x74, RET 4.
// HALO2_REFERENCE_SOUND_AC97_LOAD_DSP_IMAGE=1 restores translated body.
// HALO2_VERIFY_SOUND_AC97_LOAD_DSP_IMAGE=1 verifies against reference.
#include "audio/native_tu15_sound_ac97_load_dsp_image_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_load_dsp_image_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_load_dsp_image;
using Access = logic::sound_ac97_load_dsp_image::Access;
using Outcome = logic::sound_ac97_load_dsp_image::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_LOAD_DSP_IMAGE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_LOAD_DSP_IMAGE"); return v; }
enum Branch : unsigned { loaded_with_ctor, loaded_after_alloc_null, branch_count };
static_assert(unsigned(Outcome::loaded_after_alloc_null) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 load DSP image"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38f6ffu, 0x38f710u, 0x38f72du,
    0x38f734u, 0x38f746u, 0x38f758u, 0x38f75bu,
    0x38f767u, 0x38f76eu,
    0x38f788u, 0x38f78bu, 0x38f791u, 0x38f79fu,
    0x38f7a2u, 0x38f7a8u,
    0x38f7b2u, 0x38f7c1u, 0x38f7c4u,
    0x38f7d0u, 0x38f7d2u, 0x38f7d5u, 0x38f7d9u,
    0x38f7deu, 0x38f7e1u, 0x38f7e4u, 0x38f7e7u,
    0x38f7fbu, 0x38f7feu,
    0x38f80au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::scratch_sz_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::dev_arg_r: case Access::loop_len1_r: case Access::loop_len2_r:
        case Access::ring_state_r: case Access::base_state_r: case Access::scratch_sz_r:
            this->gp[eax] = v; break;
        case Access::img_seg0_r: case Access::img_seg1_r: case Access::loop_img_r:
        case Access::img_hdr_r: case Access::img_state_r:
            this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_frame() {
        this->push(0x38f6f4u, this->gp[Register::ebp]);
        this->gp[Register::ebp] = this->gp[esp] - 0x74u;
        this->gp[esp] = this->flags.minus(this->gp[esp], 0x94u, 4);
        return this->gp[Register::ebp];
    }
    std::uint32_t prolog_save_and_push_alloc() {
        this->push(0x38f702u, this->gp[ebx]);
        this->push(0x38f703u, this->gp[esi]);
        this->push(0x38f704u, this->gp[edi]);
        this->push(0x38f705u, 1u);
        this->push(0x38f707u, 0x28u);
        this->gp[esi] = this->gp[ecx];
        this->push(0x38f70bu, logic::kAllocTag);
        return this->gp[esi];
    }
    std::uint32_t call_alloc() {
        this->call_routed(route, 0x38f713u, 0x38f718u, logic::kAllocTarget);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        return this->gp[eax];
    }
    bool check_alloc_nonnull(std::uint32_t img) {
        this->flags.minus(img, this->gp[ebx], 4);
        return !this->flags.zf;
    }
    std::uint32_t call_ctor(std::uint32_t img) {
        this->push(0x38f71eu, this->gp[ebx]);
        this->gp[ecx] = img;
        this->call_routed(route, 0x38f721u, 0x38f726u, logic::kCtorTarget);
        return this->gp[eax];
    }
    std::uint32_t zero_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        return 0u;
    }
    void prep_init(std::uint32_t img) {
        this->push(0x38f72au, this->gp[ebx]);
        this->gp[ecx] = img;
    }
    void call_init() { this->call_routed(route, 0x38f72fu, 0x38f734u, logic::kInitTarget); }
    void call_upload_seg0(std::uint32_t) {
        this->push(0x38f736u, 0x320u);
        this->push(0x38f73bu, logic::kStaticSeg0);
        this->push(0x38f740u, this->gp[ebx]);
        this->call_routed(route, 0x38f741u, 0x38f746u, logic::kUploadTarget);
    }
    void prep_upload_seg1(std::uint32_t) {
        this->gp[eax] = logic::kStaticSeg1;
        this->push(0x38f74du, 0x5fcu);
        this->push(0x38f752u, this->gp[eax]);
        this->push(0x38f753u, 0x600u);
    }
    void call_upload() { this->call_routed(route, 0x38f762u, 0x38f767u, logic::kUploadTarget); }
    std::uint32_t init_cursor_300() { this->gp[edi] = 0x300u; return 0x300u; }
    void call_query_effect(std::uint32_t len_addr, std::uint32_t ptr_addr, std::uint32_t idx) {
        this->gp[eax] = len_addr;
        this->push(0x38f77du, this->gp[eax]);
        this->gp[eax] = ptr_addr;
        this->push(0x38f781u, this->gp[eax]);
        this->push(0x38f782u, idx);
        this->call_routed(route, 0x38f783u, 0x38f788u, logic::kQueryEffectTarget);
    }
    void push_effect_len_bytes(std::uint32_t, std::uint32_t elen) {
        this->gp[eax] = this->flags.shift(elen, 2u, 4);
        this->push(0x38f790u, this->gp[eax]);
    }
    void push_effect_ptr_and_off(std::uint32_t eptr, std::uint32_t cursor) {
        this->push(0x38f791u, eptr);
        this->gp[eax] = this->flags.shift(cursor, 2u, 4);
        this->push(0x38f799u, this->gp[eax]);
    }
    void call_upload_loop() { this->call_routed(route, 0x38f79au, 0x38f79fu, logic::kUploadTarget); }
    std::uint32_t add_cursor(std::uint32_t cursor, std::uint32_t delta) {
        this->gp[edi] = this->flags.plus(cursor, delta, 4);
        return this->gp[edi];
    }
    std::uint32_t inc_idx(std::uint32_t idx) {
        this->gp[ebx] = this->flags.increment(idx, 4, false);
        return this->gp[ebx];
    }
    bool cmp_idx_below_6(std::uint32_t idx) {
        this->flags.minus(idx, 6u, 4);
        return this->flags.cf;
    }
    std::uint32_t prep_upload_hdr(std::uint32_t, std::uint32_t cursor) {
        this->push(0x38f7b4u, 0x60u);
        this->gp[ebx] = cursor;
        this->push(0x38f7b8u, logic::kStaticHeader);
        this->gp[ebx] = this->flags.shift(this->gp[ebx], 2u, 4);
        this->push(0x38f7c0u, this->gp[ebx]);
        return this->gp[ebx];
    }
    void call_upload_hdr() { this->call_routed(route, 0x38f7cbu, 0x38f7d0u, logic::kUploadTarget); }
    std::uint32_t add_state_off(std::uint32_t base, std::uint32_t off) {
        this->gp[eax] = this->flags.plus(base, off, 4);
        return this->gp[eax];
    }
    std::uint32_t prep_upload_desc(std::uint32_t desc_addr, std::uint32_t cursor) {
        this->push(0x38f7eau, 0x90u);
        this->gp[eax] = desc_addr;
        this->push(0x38f7f2u, this->gp[eax]);
        this->gp[edi] = this->flags.plus(cursor, 0x18u, 4);
        this->push(0x38f7f6u, 0x400u);
        return this->gp[edi];
    }
    void call_upload_desc() { this->call_routed(route, 0x38f805u, 0x38f80au, logic::kUploadTarget); }
    void call_commit_and_finish(std::uint32_t mgr, std::uint32_t ssz) {
        this->gp[eax] = this->flags.plus(ssz, 0xffffd000u, 4);
        this->push(0x38f814u, this->gp[eax]);
        this->gp[ecx] = mgr;
        this->call_routed(route, 0x38f817u, 0x38f81cu, logic::kCommitTarget);
        this->gp[edi] = this->pop(0x38f81cu);
        this->gp[esi] = this->pop(0x38f81du);
        this->gp[ebx] = this->pop(0x38f81eu);
        this->gp[Register::ebp] = this->flags.plus(this->gp[Register::ebp], 0x74u, 4);
        this->gp[esp] = this->gp[Register::ebp];
        this->gp[Register::ebp] = this->pop(0x38f822u);
        this->ret(0x38f823u, 4u);
        this->publish(0x38f823u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::sound_ac97_load_dsp_image::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38f6f4u, 0x38f823u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_ac97_load_dsp_image_detail
