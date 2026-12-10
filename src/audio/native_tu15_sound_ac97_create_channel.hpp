#pragma once
// Boundary adapter for AC97 channel factory, 38EEF1
// (native_tu15_sound_ac97_create_channel_systems.hpp).
// ABI: thiscall(ecx=device, channel_id, out_channel_ptr) -> hresult, RET 8.
// HALO2_REFERENCE_SOUND_AC97_CREATE_CHANNEL=1 restores translated body.
// HALO2_VERIFY_SOUND_AC97_CREATE_CHANNEL=1 verifies against reference.
#include "audio/native_tu15_sound_ac97_create_channel_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_create_channel_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_create_channel;
using Access = logic::sound_ac97_create_channel::Access;
using Outcome = logic::sound_ac97_create_channel::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_CREATE_CHANNEL"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_CREATE_CHANNEL"); return v; }
enum Branch : unsigned { alloc_failed, created_without_out_ptr, created_with_out_ptr, branch_count };
static_assert(unsigned(Outcome::created_with_out_ptr) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 create channel"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38eef6u, 0x38eef6u, 0x38ef15u,
    0x38ef1au, 0x38ef1cu, 0x38ef23u,
    0x38ef2au, 0x38ef41u, 0x38ef48u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_val_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::id_arg_r || a == Access::out_ptr_r) this->gp[ecx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_frame() {
        this->push(0x38eef1u, this->gp[Register::ebp]);
        this->gp[Register::ebp] = this->gp[esp];
        this->push(0x38eef4u, this->gp[ecx]);
        this->push(0x38eef5u, this->gp[ecx]);
        return this->gp[Register::ebp];
    }
    std::uint32_t zero_with_and(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    std::uint32_t prolog_lock() {
        this->push(0x38eefau, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
        this->gp[ecx] = this->gp[Register::ebp] - 8u;
        this->call_routed(route, 0x38ef00u, 0x38ef05u, logic::kLockAcquireTarget);
        return this->gp[esi];
    }
    std::uint32_t alloc_channel() {
        this->push(0x38ef05u, 1u);
        this->push(0x38ef07u, 0x30u);
        this->push(0x38ef09u, logic::kAllocTag);
        this->call_routed(route, 0x38ef0eu, 0x38ef13u, logic::kAllocTarget);
        return this->gp[eax];
    }
    bool test_alloc(std::uint32_t ch) {
        this->flags.logic(ch & ch, 4);
        return !this->flags.zf;
    }
    std::uint32_t zero_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        return 0u;
    }
    bool compute_hr(std::uint32_t ch) {
        std::uint32_t v = ch;
        v = this->flags.minus(0u, v, 4);
        v = this->flags.borrow(v, v, 4);
        v = this->flags.logic(v & 0x7ff8fff2u, 4);
        v = this->flags.plus(v, 0x8007000eu, 4);
        this->gp[esi] = v;
        return this->flags.sf;
    }
    bool test_out_ptr(std::uint32_t p) {
        this->flags.logic(p & p, 4);
        return !this->flags.zf;
    }
    void unlock_and_return() {
        this->gp[ecx] = this->gp[Register::ebp] - 8u;
        this->call_routed(route, 0x38ef4du, 0x38ef52u, logic::kLockReleaseTarget);
        this->gp[eax] = this->gp[esi];
        this->gp[esi] = this->pop(0x38ef54u);
        this->gp[esp] = this->gp[Register::ebp];
        this->gp[Register::ebp] = this->pop(0x38ef55u);
        this->ret(0x38ef56u, 8u);
        this->publish(0x38ef56u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::sound_ac97_create_channel::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38eef1u, 0x38ef56u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_ac97_create_channel_detail
