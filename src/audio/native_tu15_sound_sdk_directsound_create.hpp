#pragma once
// Boundary adapter for DirectSoundCreate public entry point, 387877
// (native_tu15_sound_sdk_directsound_create_systems.hpp).
// ABI: stdcall (guid, IDirectSound **out, unk_outer) -> HRESULT, RET 12.
#include "audio/native_tu15_sound_sdk_directsound_create_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_directsound_create_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_directsound_create;
using Access = logic::sound_sdk_directsound_create::Access;
using Outcome = logic::sound_sdk_directsound_create::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_DIRECTSOUND_CREATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_DIRECTSOUND_CREATE"); return v; }
enum Branch : unsigned { failed_unlocked, failed_locked, created_unlocked, created_locked, branch_count };
static_assert(unsigned(Outcome::created_locked) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK DirectSoundCreate"}; return v; }

inline constexpr std::uint32_t sites[]{0x387894u, 0x3878a2u, 0x3878a5u, 0x3878b0u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::leave_cs_fn_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::local_obj_r || a == Access::arg_out_ptr_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog() {
        this->push(0x387877u, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->push(0x38787au, this->gp[ecx]);
        this->push(0x38787bu, this->gp[esi]);
        this->push(0x38787cu, this->gp[edi]);
        return this->gp[ebp];
    }
    bool enter_lock() {
        this->call_routed(route, 0x38787du, 0x387882u, logic::kEnterApiLockTarget);
        this->gp[esi] = this->gp[eax] & 0xffu;
        return this->gp[esi] != 0u;
    }
    bool create_singleton(std::uint32_t out_local) {
        this->gp[eax] = out_local;
        this->push(0x387888u, out_local);
        this->call_routed(route, 0x387889u, 0x38788eu, logic::kCreateSingletonTarget);
        this->gp[edi] = this->gp[eax];
        this->flags.logic(this->gp[edi] & this->gp[edi], 4);
        return this->flags.sf == this->flags.of;
    }
    std::uint32_t adjust_iface_ptr(std::uint32_t obj) {
        this->gp[ecx] = obj;
        this->gp[eax] = this->flags.plus(obj, 8u, 4);
        this->gp[ecx] = this->flags.minus(0u, this->gp[ecx], 4);
        this->gp[ecx] = this->flags.borrow(this->gp[ecx], this->gp[ecx], 4);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & this->gp[eax], 4);
        return this->gp[ecx];
    }
    bool test_locked_zero() {
        this->flags.logic(this->gp[esi] & this->gp[esi], 4);
        return this->flags.zf;
    }
    void push_cs_addr(std::uint32_t addr) { this->push(0x3878abu, addr); }
    void call_leave_cs(std::uint32_t target) { this->call_routed(route, 0x3878b0u, 0x3878b6u, target); }
    void finish() {
        this->gp[eax] = this->gp[edi];
        this->gp[edi] = this->pop(0x3878b8u);
        this->gp[esi] = this->pop(0x3878b9u);
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x3878bau);
        this->ret(0x3878bbu, 12u);
        this->publish(0x3878bbu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_directsound_create::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x387877u, 0x3878bbu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_sdk_directsound_create_detail
