#pragma once
// Boundary adapter for Havok vehicle auxiliary object factory, 305140
// (native_tu15_havok_aux_object_create_systems.hpp).
// ABI: [ESP+0x10] = ctor_param -> EAX = created_object, RET 0.
// HALO2_REFERENCE_HAVOK_AUX_OBJECT_CREATE=1 restores the translated body.
// HALO2_VERIFY_HAVOK_AUX_OBJECT_CREATE=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/vehicles/native_tu15_havok_aux_object_create_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_havok_aux_object_create_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_aux_object_create;
using Access = logic::havok_aux_object_create::Access;
using Outcome = logic::havok_aux_object_create::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_AUX_OBJECT_CREATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_AUX_OBJECT_CREATE"); return v; }
enum Branch : unsigned {
    created,
    branch_count,
};
static_assert(unsigned(Outcome::created) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok aux object create"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x305147u, // seh_prev_read
    0x30514eu, // seh_head_install_write
    0x305156u, // allocator_ptr_read
    0x30515cu, // allocator_vtable_read
    0x305163u, // allocator_fn_read
    0x305168u, // obj_mem_size_write
    0x30516eu, // local_obj_save_write
    0x305172u, // arg_init_param_read
    0x305179u, // seh_state_zero_write
    0x305186u, // seh_saved_prev_read
    0x30518au, // obj_vtable_write
    0x305193u, // seh_head_restore_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::seh_head_restore_write) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t fs_base_val() const { return this->s.fs_base; }

    void push_seh_prologue(std::uint32_t state_val, std::uint32_t handler) {
        this->push(0x305140u, state_val);
        this->push(0x305142u, handler);
    }
    void push_prev_seh(std::uint32_t prev) { this->push(0x30514du, prev); }
    void push_ecx() { this->push(0x305155u, this->gp[ecx]); }
    void push_alloc_args(std::uint32_t cls, std::uint32_t sz) {
        this->push(0x30515eu, this->gp[esi]);
        this->push(0x30515fu, cls);
        this->push(0x305161u, sz);
    }
    std::uint32_t call_allocator(std::uint32_t fn) {
        this->call_routed(route, 0x305163u, 0x305166u, fn);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    void push_ctor_arg_and_set_this(std::uint32_t param, std::uint32_t obj) {
        this->push(0x305176u, param);
        this->gp[ecx] = obj;
    }
    void call_base_ctor(std::uint32_t target) { this->call_routed(route, 0x305181u, 0x305186u, target); }
    void set_result_and_pop_esi(std::uint32_t obj) {
        this->gp[eax] = obj;
        this->gp[esi] = this->pop(0x305192u);
    }
    void finish(std::uint32_t esp_add) {
        this->gp[esp] = this->flags.plus(this->gp[esp], esp_add, 4);
        this->ret(0x30519du, 0u);
        this->publish(0x30519du);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == seh_prev_read || a == allocator_vtable_read) this->gp[eax] = value;
        else if (a == allocator_ptr_read || a == arg_init_param_read || a == seh_saved_prev_read)
            this->gp[ecx] = value;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::havok_aux_object_create::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x305140u, 0x30519du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_havok_aux_object_create_detail
