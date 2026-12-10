#pragma once
// Boundary adapter for sound startup silence buffer allocator, 227EA0
// (native_tu15_sound_startup_alloc_silence_buffer_systems.hpp).
// ABI: stdcall [esp+4] = out_buffer_ptr* -> void, RET 4.
// HALO2_REFERENCE_SOUND_STARTUP_ALLOC_SILENCE_BUFFER=1 restores the translated body.
// HALO2_VERIFY_SOUND_STARTUP_ALLOC_SILENCE_BUFFER=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_startup_alloc_silence_buffer_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_startup_alloc_silence_buffer_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_startup_alloc_silence_buffer;
using Access = logic::sound_startup_alloc_silence_buffer::Access;
using Outcome = logic::sound_startup_alloc_silence_buffer::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_STARTUP_ALLOC_SILENCE_BUFFER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_STARTUP_ALLOC_SILENCE_BUFFER"); return v; }
enum Branch : unsigned {
    allocated_silence_buffer,
    branch_count,
};
static_assert(unsigned(Outcome::allocated_silence_buffer) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound startup alloc silence buffer"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x227ea5u, 0x227eabu, 0x227eafu, 0x227eb4u, 0x227eb8u, 0x227ebdu, 0x227ec1u, 0x227ec6u, 0x227ecbu, 0x227ed4u,
    0x227ed8u, 0x227eebu, 0x227eefu, 0x227f02u,
    0x227f06u, 0x227f0bu, 0x227f10u, 0x227f14u, 0x227f18u, 0x227f1du, 0x227f24u,
    0x227f29u, 0x227f31u, 0x227f35u, 0x227f39u, 0x227f3du, 0x227f45u,
    0x227f4eu, 0x227f54u, 0x227f6au, 0x227f7cu, 0x227f95u,
    0x227f97u, 0x227fa2u, 0x227fadu, 0x227fbcu, 0x227fc9u, 0x227fcdu, 0x227fd4u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_buf_ptr_write) + 1u);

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
    std::uint32_t edi_val() const { return this->gp[edi]; }
    std::uint32_t step4() const { return (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u; }

    void sub_frame_and_zero_eax(std::uint32_t frame) {
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }
    void zero_ecx() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
    }
    void push_ebx() { this->push(0x227eb3u, this->gp[ebx]); }
    void push_ebp() { this->push(0x227ebcu, this->gp[ebp]); }
    void push_esi() { this->push(0x227ec5u, this->gp[esi]); }
    std::uint32_t prep_fmt_ptr_and_push_edi() {
        this->gp[edx] = this->gp[esp] + 0x24u;
        this->push(0x227ed3u, this->gp[edi]);
        return this->gp[edx];
    }
    std::uint32_t prep_mixbins_and_regs() {
        this->gp[eax] = this->gp[esp] + 0x18u;
        this->gp[edx] = this->gp[esp] + 0x10u;
        this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebp], 4);
        this->gp[ebx] = 1u;
        return this->gp[eax];
    }
    std::uint32_t push_create_args(std::uint32_t silence_bytes) {
        this->push(0x227ef3u, this->gp[edx]);
        this->gp[eax] = this->gp[esp] + 0x40u;
        this->gp[edi] = silence_bytes;
        this->gp[ecx] = this->gp[esp] + 0x24u;
        this->push(0x227f01u, this->gp[eax]);
        return this->gp[ecx];
    }
    void call_create_sound_buf(std::uint32_t target) {
        this->call_routed(route, 0x227f49u, 0x227f4eu, target);
    }
    AllocResult compute_aligned_alloc(std::uint32_t base, std::uint32_t cur_off,
                                      std::uint32_t pad, std::uint32_t mask) {
        this->gp[ecx] = this->flags.plus(base, cur_off, 4);
        this->gp[esi] = this->gp[ecx] + pad;
        this->gp[esi] = this->flags.logic(this->gp[esi] & mask, 4);
        this->gp[eax] = this->gp[esi];
        this->gp[eax] = this->flags.minus(this->gp[eax], this->gp[ecx], 4);
        this->gp[eax] = this->flags.plus(this->gp[eax], this->gp[edi], 4);
        this->gp[edx] = this->flags.plus(this->gp[edx], this->gp[eax], 4);
        return {this->gp[esi], this->gp[eax], this->gp[edx]};
    }
    void prepare_log_call(std::uint32_t arena_name, std::uint32_t tag) {
        this->push(0x227f6eu, arena_name);
        this->gp[edi] = tag;
        this->gp[eax] = this->gp[esp] + 0x18u;
    }
    void call_log_alloc(std::uint32_t target) {
        this->call_routed(route, 0x227f82u, 0x227f87u, target);
    }
    void prepare_zero_fill(std::uint32_t silence_bytes, std::uint32_t dwords, std::uint32_t dst) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->push(0x227f89u, silence_bytes);
        this->gp[ecx] = dwords;
        this->gp[edi] = dst;
    }
    void step_zero_fill() {
        this->gp[edi] += step4();
        --this->gp[ecx];
    }
    void call_set_buffer_data(std::uint32_t data_ptr, std::uint32_t buf, std::uint32_t target) {
        this->push(0x227f9bu, data_ptr);
        this->push(0x227f9cu, buf);
        this->call_routed(route, 0x227f9du, 0x227fa2u, target);
    }
    void call_set_loop_region(std::uint32_t buf, std::uint32_t target) {
        this->push(0x227fa6u, this->gp[ebp]);
        this->push(0x227fa7u, buf);
        this->call_routed(route, 0x227fa8u, 0x227fadu, target);
    }
    void call_set_volume(std::uint32_t vol, std::uint32_t buf, std::uint32_t target) {
        this->push(0x227fb1u, vol);
        this->push(0x227fb6u, buf);
        this->call_routed(route, 0x227fb7u, 0x227fbcu, target);
    }
    void call_play_buffer(std::uint32_t buf, std::uint32_t target) {
        this->push(0x227fc0u, this->gp[ebx]);
        this->push(0x227fc1u, this->gp[ebp]);
        this->push(0x227fc2u, this->gp[ebp]);
        this->push(0x227fc3u, buf);
        this->call_routed(route, 0x227fc4u, 0x227fc9u, target);
    }
    void pop_edi_esi_ebp() {
        this->gp[edi] = this->pop(0x227fd1u);
        this->gp[esi] = this->pop(0x227fd2u);
        this->gp[ebp] = this->pop(0x227fd3u);
    }
    void finish(std::uint32_t frame, std::uint32_t pop_bytes) {
        this->gp[ebx] = this->pop(0x227fd6u);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x227fdau, pop_bytes);
        this->publish(0x227fdau);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case arena_offset_read:
        case buf_ptr_data_read:
        case buf_ptr_play_read: this->gp[edx] = v; break;
        case arena_base_read:
        case buf_ptr_vol_read:
        case arg_out_ptr_read: this->gp[ecx] = v; break;
        case buf_ptr_loop_read:
        case buf_ptr_out_read: this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_startup_alloc_silence_buffer::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x227ea0u, 0x227fdau, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_startup_alloc_silence_buffer_detail
