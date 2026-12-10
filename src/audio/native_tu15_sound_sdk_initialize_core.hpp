#pragma once
// Boundary adapter for DirectSound core subsystem initialization, 3876D1
// (native_tu15_sound_sdk_initialize_core_systems.hpp).
// ABI: stdcall (DirectSoundCoreState *core) -> HRESULT, RET 4.
#include "audio/native_tu15_sound_sdk_initialize_core_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_initialize_core_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_initialize_core;
using Access = logic::sound_sdk_initialize_core::Access;
using Outcome = logic::sound_sdk_initialize_core::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_INITIALIZE_CORE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_INITIALIZE_CORE"); return v; }
enum Branch : unsigned { oom_settings, oom_apu, apu_init_failed, oom_silent_buf, mixbin_loop_finished, branch_count };
static_assert(unsigned(Outcome::mixbin_loop_finished) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK initialize core"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x3876f3u, 0x3876f6u, 0x387721u, 0x38773bu, 0x387768u, 0x387775u, 0x38777cu,
    0x387783u, 0x38778au, 0x387792u, 0x3877a4u, 0x3877aau, 0x3877b7u, 0x3877c1u,
    0x3877c7u, 0x3877c7u, 0x3877dau, 0x3877ddu, 0x3877ecu, 0x3877f8u, 0x3877f8u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::loop_base_inc_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_core_r) this->gp[esi] = v;
        else if (a == Access::loop_base_r || a == Access::created_buf1_r) this->gp[ecx] = v;
        else if (a == Access::silent_buf_r || a == Access::created_buf2_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_and_alloc_settings() {
        this->push(0x3876d1u, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->gp[esp] = this->flags.minus(this->gp[esp], 0x60u, 4);
        this->push(0x3876d7u, 0xb4u);
        this->call_routed(route, 0x3876dcu, 0x3876e1u, logic::kAllocObjectTarget);
        return this->gp[ebp];
    }
    std::uint32_t construct_settings_if_allocated() {
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        this->gp[ecx] = this->pop(0x3876e3u);
        if (!this->flags.zf) {
            this->gp[ecx] = this->gp[eax];
            this->call_routed(route, 0x3876e8u, 0x3876edu, logic::kConstructSettingsTarget);
        } else {
            this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        }
        return this->gp[eax];
    }
    void push_ebx_esi() {
        this->push(0x3876f1u, this->gp[ebx]);
        this->push(0x3876f2u, this->gp[esi]);
    }
    bool settings_oom(std::uint32_t ptr) {
        this->gp[eax] = this->flags.minus(0u, ptr, 4);
        this->push(0x3876fbu, this->gp[edi]);
        this->gp[eax] = this->flags.borrow(this->gp[eax], this->gp[eax], 4);
        this->gp[edi] = 0x7ff8fff2u;
        this->gp[eax] = this->flags.logic(this->gp[eax] & this->gp[edi], 4);
        this->gp[ebx] = 0x8007000eu;
        this->gp[eax] = this->flags.plus(this->gp[eax], this->gp[ebx], 4);
        return this->flags.sf;
    }
    std::uint32_t alloc_apu() {
        this->push(0x387712u, 0x540u);
        this->call_routed(route, 0x387717u, 0x38771cu, logic::kAllocObjectTarget);
        return this->gp[eax];
    }
    bool test_allocated(std::uint32_t raw) {
        this->flags.logic(raw & raw, 4);
        this->gp[ecx] = this->pop(0x38771eu);
        return !this->flags.zf;
    }
    std::uint32_t construct_apu(std::uint32_t raw, std::uint32_t sptr) {
        this->push(0x387721u, sptr);
        this->gp[ecx] = raw;
        this->call_routed(route, 0x387726u, 0x38772bu, logic::kConstructApuTarget);
        this->gp[ecx] = this->gp[eax];
        return this->gp[ecx];
    }
    void zero_ecx() { this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4); }
    bool apu_to_hresult(std::uint32_t ptr) {
        this->gp[eax] = ptr;
        this->gp[eax] = this->flags.minus(0u, this->gp[eax], 4);
        this->gp[eax] = this->flags.borrow(this->gp[eax], this->gp[eax], 4);
        this->gp[eax] = this->flags.logic(this->gp[eax] & this->gp[edi], 4);
        this->gp[eax] = this->flags.plus(this->gp[eax], this->gp[ebx], 4);
        return this->flags.sf;
    }
    bool init_apu_failed() {
        this->call_routed(route, 0x387744u, 0x387749u, logic::kInitApuTarget);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->flags.sf != this->flags.of;
    }
    void rep_stosd(std::uint32_t pc) {
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 4294967292u : 4u;
        while (this->gp[ecx]) {
            this->store(pc, this->gp[edi], 4, this->gp[eax]);
            this->gp[edi] += delta;
            --this->gp[ecx];
        }
    }
    void zero_local_descriptors(std::uint32_t ebp_val) {
        this->push(0x387751u, 6u);
        this->gp[ecx] = this->pop(0x387753u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->push(0x387756u, 0x10u);
        this->gp[edi] = ebp_val + 0xffffffe0u;
        rep_stosd(0x38775bu);
        this->gp[ecx] = this->pop(0x38775du);
        this->gp[edi] = ebp_val + 0xffffffa0u;
        rep_stosd(0x387761u);
    }
    void push_silent_zero_flag() { this->push(0x387763u, 1u); }
    std::uint32_t set_eax(std::uint32_t v) { this->gp[eax] = v; return v; }
    void push_silent_size() { this->push(0x38776bu, 0x40u); }
    void push_silent_tag() { this->push(0x387770u, logic::kAllocTagDsob); }
    std::uint32_t call_alloc_silent() {
        this->call_routed(route, 0x38778du, 0x387792u, logic::kAllocTrackedTarget);
        return this->gp[eax];
    }
    bool silent_oom(std::uint32_t ptr) {
        this->gp[eax] = this->flags.minus(0u, ptr, 4);
        this->gp[eax] = this->flags.borrow(this->gp[eax], this->gp[eax], 4);
        this->gp[eax] = this->flags.logic(this->gp[eax] & 0x7ff8fff2u, 4);
        this->gp[eax] = this->flags.plus(this->gp[eax], this->gp[ebx], 4);
        return this->flags.sf;
    }
    void zero_edi() { this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4); }
    std::uint32_t init_buf_slot_ptr(std::uint32_t core) {
        this->gp[ebx] = core + 0x18u;
        return this->gp[ebx];
    }
    bool below_32(std::uint32_t v) {
        this->flags.minus(v, 0x20u, 4);
        return this->flags.cf;
    }
    void zero_eax() { this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4); }
    std::uint32_t compute_bin_id(std::uint32_t base_bin, std::uint32_t idx) {
        this->gp[edx] = base_bin + idx;
        return this->gp[edx];
    }
    bool step_bin_idx(std::uint32_t &idx) {
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        idx = this->gp[eax];
        this->flags.minus(this->gp[eax], 8u, 4);
        return this->flags.cf;
    }
    bool equals_31(std::uint32_t v) {
        this->flags.minus(v, 0x1fu, 4);
        return this->flags.zf;
    }
    std::uint32_t dec32(std::uint32_t v) { return this->flags.increment(v, 4, true); }
    bool create_buffer_ok(std::uint32_t desc_addr, std::uint32_t slot_ptr, std::uint32_t core) {
        this->push(0x3877cau, this->gp[edi]);
        this->push(0x3877cbu, slot_ptr);
        this->gp[eax] = desc_addr;
        this->push(0x3877cfu, desc_addr);
        this->push(0x3877d0u, core);
        this->call_routed(route, 0x3877d1u, 0x3877d6u, logic::kCreateBufferTarget);
        this->flags.minus(this->gp[eax], this->gp[edi], 4);
        return this->flags.sf == this->flags.of;
    }
    bool set_buffer_data_ok(std::uint32_t sbuf, std::uint32_t b1) {
        this->push(0x3877dfu, 0x40u);
        this->push(0x3877e1u, sbuf);
        this->push(0x3877e2u, b1);
        this->call_routed(route, 0x3877e3u, 0x3877e8u, logic::kSetBufferDataTarget);
        this->flags.minus(this->gp[eax], this->gp[edi], 4);
        return this->flags.sf == this->flags.of;
    }
    void play_buffer(std::uint32_t b2) {
        this->push(0x3877eeu, 1u);
        this->push(0x3877f0u, this->gp[edi]);
        this->push(0x3877f1u, this->gp[edi]);
        this->push(0x3877f2u, b2);
        this->call_routed(route, 0x3877f3u, 0x3877f8u, logic::kPlayBufferTarget);
    }
    std::uint32_t add8(std::uint32_t v) { return this->flags.plus(v, 8u, 4); }
    bool advance_slot_and_check_hr(std::uint32_t &slot_ptr) {
        this->gp[ebx] = this->flags.plus(this->gp[ebx], 4u, 4);
        slot_ptr = this->gp[ebx];
        this->flags.minus(this->gp[eax], this->gp[edi], 4);
        return this->flags.sf == this->flags.of;
    }
    void finish() {
        this->gp[edi] = this->pop(0x387803u);
        this->gp[esi] = this->pop(0x387804u);
        this->gp[ebx] = this->pop(0x387805u);
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x387806u);
        this->ret(0x387807u, 4u);
        this->publish(0x387807u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_initialize_core::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x3876d1u, 0x387807u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_sdk_initialize_core_detail
