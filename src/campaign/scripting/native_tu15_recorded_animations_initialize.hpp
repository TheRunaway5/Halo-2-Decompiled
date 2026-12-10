#pragma once
// Boundary adapter for recorded animations data-array initializer, 2035B0
// (native_tu15_recorded_animations_initialize_systems.hpp).
// ABI: void -> void (RET 0).
// HALO2_REFERENCE_RECORDED_ANIMATIONS_INITIALIZE=1 restores the translated body.
// HALO2_VERIFY_RECORDED_ANIMATIONS_INITIALIZE=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "campaign/scripting/native_tu15_recorded_animations_initialize_systems.hpp"

namespace halo2::native_recorded_animations_initialize_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_recorded_animations_initialize;
using Access = logic::recorded_animations_initialize::Access;
using Outcome = logic::recorded_animations_initialize::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RECORDED_ANIMATIONS_INITIALIZE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RECORDED_ANIMATIONS_INITIALIZE"); return v; }
enum Branch : unsigned { allocation_null, initialized, branch_count };
static_assert(unsigned(Outcome::initialized) == Branch::initialized);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Recorded animations initialize"}; return v; }

template<class State, class Route, class InitArray> struct Adapter : Port<State> {
    Route route;
    InitArray init_array;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r, InitArray i)
        : Port<State>(s, c, t, {}), route(r), init_array(i) {}

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::allocator_ptr_read: return 0x2035b0u;
        case Access::allocator_vtable_read: return 0x2035b6u;
        case Access::allocator_vfn_read: return 0x2035c1u;
        case Access::header_flags_read: return 0x2035e2u;
        case Access::header_flags_write: return 0x2035e2u;
        case Access::global_ptr_write: return 0x2035e8u;
        }
        return 0x2035b0u;
    }

    void prepare_alloc_call(std::uint32_t alloc_obj, std::uint32_t alloc_bytes) {
        this->push(0x2035b8u, this->gp[esi]);
        this->push(0x2035b9u, this->gp[edi]);
        this->push(0x2035bau, alloc_bytes);
        this->gp[edi] = alloc_obj;
    }

    std::uint32_t call_allocator(std::uint32_t vfn) {
        this->call_routed(route, 0x2035c1u, 0x2035c3u, vfn);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }

    bool header_non_null(std::uint32_t header) {
        this->flags.logic(header & header, 4);
        return !this->flags.zf;
    }

    void call_data_array_init(std::uint32_t header, std::uint32_t name_ptr,
                              std::uint32_t stride, std::uint32_t count) {
        this->push(0x2035c9u, this->gp[ebx]);
        this->push(0x2035cau, this->gp[edi]);
        this->push(0x2035cbu, name_ptr);
        this->push(0x2035d0u, header);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[edx] = stride;
        this->gp[ebx] = count;
        this->call(0x2035ddu, 0x2035e2u, logic::data_array_init_target, init_array);
    }

    std::uint32_t or_header_flag(std::uint32_t old_val, std::uint32_t bit) {
        return this->flags.logic((old_val & 0xffu) | bit, 1);
    }

    void pop_ebx() { this->gp[ebx] = this->pop(0x2035e6u); }
    void pop_edi() { this->gp[edi] = this->pop(0x2035e7u); }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::allocator_ptr_read: this->gp[ecx] = value; break;
        case Access::allocator_vtable_read: this->gp[eax] = value; break;
        default: break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->gp[esi] = this->pop(0x2035eeu);
        this->ret(0x2035efu, 0u);
        this->publish(0x2035efu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::recorded_animations_initialize::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class InitArray>
bool bridge(State &s, Reference reference, Route route, InitArray init_array) {
    return run_owner(s, 0x2035b0u, 0x2035efu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, InitArray>(v, c, t, route, init_array);
        });
}
} // namespace halo2::native_recorded_animations_initialize_detail
