#pragma once
// Boundary adapter for sound hardware shutdown pass, 2254F0
// (native_tu15_sound_startup_shutdown_hardware_systems.hpp).
// ABI: void -> void, calls 225CA0/COM Release/384025/38400A/2B7E80, RET 0.
// HALO2_REFERENCE_SOUND_STARTUP_SHUTDOWN_HARDWARE=1 restores the translated body.
// HALO2_VERIFY_SOUND_STARTUP_SHUTDOWN_HARDWARE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_startup_shutdown_hardware_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_sound_startup_shutdown_hardware_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_startup_shutdown_hardware;
using Access = logic::sound_startup_shutdown_hardware::Access;
using Outcome = logic::sound_startup_shutdown_hardware::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_STARTUP_SHUTDOWN_HARDWARE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_STARTUP_SHUTDOWN_HARDWARE"); return v; }
enum Branch : unsigned {
    nothing_active,
    released_voices_only,
    released_mixbins_or_dsound,
    branch_count,
};
static_assert(unsigned(Outcome::released_mixbins_or_dsound) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound startup shutdown hardware"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2254f9u, 0x225509u, 0x225511u, 0x22551du, 0x225520u, 0x225523u, 0x225528u, 0x22552au, 0x225536u,
    0x225546u, 0x225550u, 0x225568u, 0x22556du, 0x225570u, 0x22557du, 0x225582u, 0x225585u,
    0x225591u, 0x2255a1u, 0x2255a7u, 0x2255b7u, 0x2255bfu, 0x2255c5u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::hw_initialized_clear_write) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void prologue_and_pre_shutdown(std::uint32_t target) {
        this->push(0x2254f0u, this->gp[ebx]);
        this->push(0x2254f1u, this->gp[ebp]);
        this->push(0x2254f2u, this->gp[esi]);
        this->push(0x2254f3u, this->gp[edi]);
        this->call_routed(route, 0x2254f4u, 0x2254f9u, target);
    }
    bool init_zero_and_has_voices_array(std::uint32_t hw, std::uint32_t off) {
        this->gp[ecx] = hw + off;
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->flags.logic(this->gp[ecx] & this->gp[ecx], 4);
        return !this->flags.zf;
    }
    void zero_ebp() {
        this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebp], 4);
    }
    bool is_positive16(std::uint16_t cnt) {
        this->flags.minus(cnt, std::uint16_t(this->gp[ebx] & 0xffffu), 2);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    std::uint32_t zero_edi() {
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        return this->gp[edi];
    }
    std::uint32_t check_voice_obj(std::uint32_t vobj, std::uint32_t hw, std::uint32_t off, std::uint32_t base_off) {
        this->flags.minus(vobj, this->gp[ebx], 4);
        this->gp[esi] = hw + off + base_off;
        return this->flags.zf ? 0u : this->gp[esi];
    }
    void push_voice_obj(std::uint32_t vobj) {
        this->push(0x22551fu, vobj);
    }
    void call_voice_release(std::uint32_t target) {
        this->call_routed(route, 0x225520u, 0x225523u, target);
    }
    bool advance_voice_loop(std::uint16_t cnt, std::uint32_t &byte_off, std::uint32_t stride) {
        this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(cnt)));
        this->gp[ebp] = this->flags.increment(this->gp[ebp], 4, false);
        this->gp[edi] = this->flags.plus(this->gp[edi], stride, 4);
        byte_off = this->gp[edi];
        this->flags.minus(this->gp[ebp], this->gp[ecx], 4);
        return this->flags.sf != this->flags.of;
    }
    bool has_mixbins_array(std::uint32_t hw, std::uint32_t off) {
        this->gp[edx] = hw + off;
        this->flags.logic(this->gp[edx] & this->gp[edx], 4);
        return !this->flags.zf;
    }
    std::uint32_t prepare_mixbin_entry(std::uint32_t hw, std::uint32_t off, std::uint32_t base_off) {
        this->gp[esi] = hw + off + base_off;
        return this->gp[esi];
    }
    bool is_nonzero_ebx_cmp(std::uint32_t val) {
        this->flags.minus(val, this->gp[ebx], 4);
        return !this->flags.zf;
    }
    void release_mixbin_sec(std::uint32_t ptr, std::uint32_t target) {
        this->push(0x225562u, ptr);
        this->call_routed(route, 0x225563u, 0x225568u, target);
    }
    void release_mixbin_pri(std::uint32_t ptr, std::uint32_t target) {
        this->push(0x225577u, ptr);
        this->call_routed(route, 0x225578u, 0x22557du, target);
    }
    bool advance_mixbin_loop(std::uint16_t cnt, std::uint32_t &byte_off, std::uint32_t stride) {
        this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(cnt)));
        this->gp[ebp] = this->flags.increment(this->gp[ebp], 4, false);
        this->gp[edi] = this->flags.plus(this->gp[edi], stride, 4);
        byte_off = this->gp[edi];
        this->flags.minus(this->gp[ebp], this->gp[ecx], 4);
        return this->flags.sf != this->flags.of;
    }
    void release_dsound(std::uint32_t ds, std::uint32_t target) {
        this->push(0x22559bu, ds);
        this->call_routed(route, 0x22559cu, 0x2255a1u, target);
    }
    void cleanup_mutex(std::uint32_t mtx, std::uint32_t target) {
        this->gp[edi] = mtx;
        this->call_routed(route, 0x2255b2u, 0x2255b7u, target);
    }
    void pop_edi_esi_ebp() {
        this->gp[edi] = this->pop(0x2255bcu);
        this->gp[esi] = this->pop(0x2255bdu);
        this->gp[ebp] = this->pop(0x2255beu);
    }
    void finish() {
        this->gp[ebx] = this->pop(0x2255c7u);
        this->ret(0x2255c8u, 0u);
        this->publish(0x2255c8u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case hw_state_ptr_read:
        case hw_state_after_voice_read:
        case hw_state_after_sec_read:
        case hw_state_after_pri_read:
        case dsound_ptr_read:
        case hw_state_final_read: this->gp[eax] = v; break;
        case voice_obj_read:
        case mixbin_sec_read:
        case mixbin_pri_read: this->gp[ecx] = v; break;
        case voice_vtable_ptr_read:
        case hw_state_after_ds_read: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_startup_shutdown_hardware::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x2254f0u, 0x2255c8u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_startup_shutdown_hardware_detail
