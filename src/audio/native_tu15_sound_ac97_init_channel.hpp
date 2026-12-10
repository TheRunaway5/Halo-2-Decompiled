#pragma once
// Boundary adapter for AC97 channel initializer, 38F104
// (native_tu15_sound_ac97_init_channel_systems.hpp).
// ABI: thiscall(ecx=channel, flags, cb, ctx) -> hresult, direct child 38EFEA, RET 12.
// HALO2_REFERENCE_SOUND_AC97_INIT_CHANNEL=1 restores translated body.
// HALO2_VERIFY_SOUND_AC97_INIT_CHANNEL=1 verifies against reference.
#include "audio/native_tu15_sound_ac97_init_channel_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_init_channel_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_init_channel;
using Access = logic::sound_ac97_init_channel::Access;
using Outcome = logic::sound_ac97_init_channel::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_INIT_CHANNEL"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_INIT_CHANNEL"); return v; }
enum Branch : unsigned {
    prd_alloc_failed, init_no_ring_buffer, ring_alloc_failed, init_with_ring_buffer, branch_count,
};
static_assert(unsigned(Outcome::init_with_ring_buffer) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 init channel"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38f109u, 0x38f109u,
    0x38f11au, 0x38f11fu,
    0x38f122u, 0x38f127u,
    0x38f12au, 0x38f137u,
    0x38f152u, 0x38f158u, 0x38f15eu, 0x38f162u, 0x38f17au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ring_w) + 1u);

template<class State, class Route, class CReset>
struct Adapter : Port<State> {
    Route &route;
    CReset &c_reset;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, CReset &cr)
        : Port<State>(s, c, t, {}), route(r), c_reset(cr) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::flags_arg_r || a == Access::cb_arg_r || a == Access::ctx_arg_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_frame() {
        this->push(0x38f104u, this->gp[Register::ebp]);
        this->gp[Register::ebp] = this->gp[esp];
        this->push(0x38f107u, this->gp[ecx]);
        this->push(0x38f108u, this->gp[ecx]);
        return this->gp[Register::ebp];
    }
    std::uint32_t zero_with_and(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    std::uint32_t prolog_lock() {
        this->push(0x38f10du, this->gp[ebx]);
        this->push(0x38f10eu, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
        this->push(0x38f111u, this->gp[edi]);
        this->gp[ecx] = this->gp[Register::ebp] - 8u;
        this->call_routed(route, 0x38f115u, 0x38f11au, logic::kLockAcquireTarget);
        return this->gp[esi];
    }
    void push_alloc_arg_1() { this->push(0x38f11du, 1u); }
    void push_alloc_arg_4() { this->push(0x38f125u, 4u); }
    void push_alloc_prd_args() {
        this->push(0x38f12du, 0x1000u);
        this->push(0x38f132u, 0x100u);
    }
    std::uint32_t call_alloc_prd() {
        this->call_routed(route, 0x38f13au, 0x38f13fu, logic::kAllocContigTarget);
        return this->gp[eax];
    }
    bool compute_hr_prd(std::uint32_t prd) {
        std::uint32_t d = prd;
        d = this->flags.minus(0u, d, 4);
        d = this->flags.borrow(d, d, 4);
        d = this->flags.logic(d & 0x7ff8fff2u, 4);
        this->gp[ebx] = 0x8007000eu;
        d = this->flags.plus(d, this->gp[ebx], 4);
        this->gp[edi] = d;
        return this->flags.sf;
    }
    void push_prd_for_phys(std::uint32_t prd) { this->push(0x38f157u, prd); }
    std::uint32_t call_get_phys(std::uint32_t fn) {
        this->call_routed(route, 0x38f158u, 0x38f15eu, fn);
        return this->gp[eax];
    }
    bool test_ring_flag(std::uint8_t fl_byte) {
        this->flags.logic(std::uint32_t(fl_byte) & 1u, 1);
        return !this->flags.zf;
    }
    std::uint32_t call_alloc_ring() {
        this->push(0x38f167u, 1u);
        this->push(0x38f169u, 4u);
        this->push(0x38f16bu, 0x1000u);
        this->push(0x38f170u, 0x2000u);
        this->call_routed(route, 0x38f175u, 0x38f17au, logic::kAllocContigTarget);
        return this->gp[eax];
    }
    void compute_hr_ring(std::uint32_t ring) {
        std::uint32_t v = ring;
        v = this->flags.minus(0u, v, 4);
        v = this->flags.borrow(v, v, 4);
        v = this->flags.logic(v & 0x7ff8fff2u, 4);
        v = this->flags.plus(v, this->gp[ebx], 4);
        this->gp[eax] = v;
        this->gp[edi] = v;
    }
    bool test_hr_negative() {
        this->flags.logic(this->gp[edi] & this->gp[edi], 4);
        return this->flags.sf != this->flags.of;
    }
    void call_reset_dma(std::uint32_t ch) {
        this->gp[ecx] = ch;
        this->call(0x38f190u, 0x38f195u, logic::kResetDmaTarget, c_reset);
    }
    void unlock_and_return() {
        this->gp[ecx] = this->gp[Register::ebp] - 8u;
        this->call_routed(route, 0x38f198u, 0x38f19du, logic::kLockReleaseTarget);
        this->gp[eax] = this->gp[edi];
        this->gp[edi] = this->pop(0x38f19fu);
        this->gp[esi] = this->pop(0x38f1a0u);
        this->gp[ebx] = this->pop(0x38f1a1u);
        this->gp[esp] = this->gp[Register::ebp];
        this->gp[Register::ebp] = this->pop(0x38f1a2u);
        this->ret(0x38f1a3u, 12u);
        this->publish(0x38f1a3u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::sound_ac97_init_channel::run(memory, *this)));
    }
};

template<class State, class Reference, class Route, class CReset>
bool bridge(State &s, Reference reference, Route route, CReset c_reset) {
    return run_owner(s, 0x38f104u, 0x38f1a3u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, CReset>(v, c, t, route, c_reset);
        });
}
} // namespace halo2::native_sound_ac97_init_channel_detail
