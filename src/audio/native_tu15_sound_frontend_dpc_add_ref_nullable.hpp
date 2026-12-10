#pragma once
// Boundary adapter for DirectSound nullable COM AddRef helper, 38524F
// (native_tu15_sound_frontend_dpc_add_ref_nullable_systems.hpp).
// ABI: stdcall (void *obj) -> void *obj (calls obj->vtable[1](obj) if non-null), RET 4.
#include "audio/native_tu15_sound_frontend_dpc_add_ref_nullable_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_add_ref_nullable_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_add_ref_nullable;
using Access = logic::sound_frontend_dpc_add_ref_nullable::Access;
using Outcome = logic::sound_frontend_dpc_add_ref_nullable::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_ADD_REF_NULLABLE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_ADD_REF_NULLABLE"); return v; }
enum Branch : unsigned { null_object, added_ref, branch_count };
static_assert(unsigned(Outcome::added_ref) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC add ref nullable"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x385250u, 0x385258u, 0x38525bu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::add_ref_fn_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_obj_r) this->gp[esi] = v;
        else if (a == Access::vtable_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void save_esi() { this->push(0x38524fu, this->gp[esi]); }
    bool test_null(std::uint32_t obj) {
        this->flags.logic(obj & obj, 4);
        return this->flags.zf;
    }
    void push_this(std::uint32_t obj) { this->push(0x38525au, obj); }
    void call_add_ref(std::uint32_t target) { this->call_routed(route, 0x38525bu, 0x38525eu, target); }
    void finish(std::uint32_t obj) {
        this->gp[eax] = obj;
        this->gp[esi] = this->pop(0x385260u);
        this->ret(0x385261u, 4u);
        this->publish(0x385261u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_add_ref_nullable::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38524fu, 0x385261u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_add_ref_nullable_detail
