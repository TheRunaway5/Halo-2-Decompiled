#pragma once
// Boundary adapter for DirectSound singleton creation or AddRef, 38780A
// (native_tu15_sound_sdk_create_singleton_systems.hpp).
// ABI: stdcall (void **out_ds) -> HRESULT, RET 4.
#include "audio/native_tu15_sound_sdk_create_singleton_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_create_singleton_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_create_singleton;
using Access = logic::sound_sdk_create_singleton::Access;
using Outcome = logic::sound_sdk_create_singleton::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_CREATE_SINGLETON"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_CREATE_SINGLETON"); return v; }
enum Branch : unsigned { reused_existing, oom_alloc, created_new, init_failed_released, branch_count };
static_assert(unsigned(Outcome::init_failed_released) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK create singleton"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38780au, 0x38781cu, 0x387820u, 0x38785eu, 0x387862u, 0x38786au, 0x38786du,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::release_fn_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::singleton_r || a == Access::arg_out_created_r || a == Access::vtable_release_r) this->gp[eax] = v;
        else if (a == Access::arg_out_existing_r) this->gp[ecx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void prolog() {
        this->push(0x38780fu, this->gp[esi]);
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
    }
    bool test_zero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.zf;
    }
    std::uint32_t call_add_ref(std::uint32_t existing) {
        this->push(0x387816u, existing);
        this->call_routed(route, 0x387817u, 0x38781cu, logic::kAddRefNullableTarget);
        return this->gp[eax];
    }
    std::uint32_t push_edi_and_alloc() {
        this->push(0x387824u, this->gp[edi]);
        this->push(0x387825u, 0x2cu);
        this->call_routed(route, 0x387827u, 0x38782cu, logic::kAllocObjectTarget);
        return this->gp[eax];
    }
    std::uint32_t construct_if_allocated(std::uint32_t raw) {
        this->flags.logic(raw & raw, 4);
        this->gp[ecx] = this->pop(0x38782eu);
        if (!this->flags.zf) {
            this->gp[ecx] = raw;
            this->call_routed(route, 0x387833u, 0x387838u, logic::kConstructDsTarget);
            this->gp[edi] = this->gp[eax];
        } else {
            this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        }
        return this->gp[edi];
    }
    bool ptr_to_hresult_failed(std::uint32_t obj) {
        this->gp[esi] = obj;
        this->gp[esi] = this->flags.minus(0u, this->gp[esi], 4);
        this->gp[esi] = this->flags.borrow(this->gp[esi], this->gp[esi], 4);
        this->gp[esi] = this->flags.logic(this->gp[esi] & 0x7ff8fff2u, 4);
        this->gp[esi] = this->flags.plus(this->gp[esi], 0x8007000eu, 4);
        return this->flags.sf;
    }
    bool init_core_failed(std::uint32_t obj) {
        this->push(0x387852u, obj);
        this->call_routed(route, 0x387853u, 0x387858u, logic::kInitCoreTarget);
        this->gp[esi] = this->gp[eax];
        this->flags.logic(this->gp[esi] & this->gp[esi], 4);
        return this->flags.sf != this->flags.of;
    }
    void push_release_this(std::uint32_t obj) { this->push(0x38786cu, obj); }
    void call_release(std::uint32_t target) { this->call_routed(route, 0x38786du, 0x387870u, target); }
    void pop_edi_and_finish() {
        this->gp[edi] = this->pop(0x387870u);
        finish();
    }
    void finish() {
        this->gp[eax] = this->gp[esi];
        this->gp[esi] = this->pop(0x387873u);
        this->ret(0x387874u, 4u);
        this->publish(0x387874u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_create_singleton::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38780au, 0x387874u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_sdk_create_singleton_detail
