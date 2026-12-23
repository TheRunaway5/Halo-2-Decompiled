#pragma once
// Boundary adapter for datum array allocation & initialization, 16E3D0
// (native_tu15_ui_script_startup_allocate_datum_array_systems.hpp).
// ABI: eax = max_count, edi = allocator, stack(name, elem_size, align_shift), RET 12.
#include "ui/native_tu15_ui_script_startup_allocate_datum_array_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_allocate_datum_array_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_allocate_datum_array;
using Access = logic::ui_script_startup_allocate_datum_array::Access;
using Outcome = logic::ui_script_startup_allocate_datum_array::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_ALLOCATE_DATUM_ARRAY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_ALLOCATE_DATUM_ARRAY"); return v; }
enum Branch : unsigned { alloc_failed, allocated_and_initialized, branch_count };
static_assert(unsigned(Outcome::allocated_and_initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup allocate datum array"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x16e3d3u, 0x16e3d7u, 0x16e3ddu, 0x16e3fbu, 0x16e403u, 0x16e409u, 0x16e415u, 0x16e415u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::header_flags_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::allocator_vtable_r: this->gp[eax] = v; break;
        case Access::align_arg_r: this->gp[ebp] = v; break;
        case Access::name_arg_r:
        case Access::elem_size_arg2_r: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t enter() {
        this->push(0x16e3d0u, this->gp[ebx]);
        this->at(0x16e3d1u);
        this->gp[ebx] = this->gp[eax];
        return this->gp[ebx];
    }

    std::uint32_t allocator_ptr() const { return this->gp[edi]; }
    std::uint32_t stack_ptr() const { return this->gp[esp]; }

    void prepare_elem_size_mul(std::uint32_t max_count) {
        this->at(0x16e3d5u);
        this->gp[edx] = max_count;
    }

    void multiply_payload(std::uint32_t elem_size) {
        this->gp[edx] = this->flags.product(this->gp[edx], elem_size);
        this->push(0x16e3dcu, this->gp[ebp]);
    }

    void compute_total_bytes_and_push(std::uint32_t max_count, std::uint32_t align_shift) {
        this->at(0x16e3e1u);
        this->gp[ecx] = max_count + 0x1fu;
        this->at(0x16e3e4u);
        this->gp[ecx] = this->flags.right(this->gp[ecx], 5u, 4, true);
        this->push(0x16e3e7u, this->gp[esi]);
        this->at(0x16e3e8u);
        this->gp[edx] = this->gp[edx] + this->gp[ecx] * 4u;
        this->at(0x16e3ebu);
        this->gp[ecx] = align_shift;
        this->at(0x16e3edu);
        this->gp[esi] = 1u;
        this->at(0x16e3f2u);
        this->gp[esi] = this->flags.shift(this->gp[esi], this->gp[ecx] & 0xffu, 4);
        this->at(0x16e3f4u);
        this->gp[ecx] = logic::kHeaderAndGuardBytes + this->gp[edx] + this->gp[esi];
        this->push(0x16e3f8u, this->gp[ecx]);
        this->at(0x16e3f9u);
        this->gp[ecx] = this->gp[edi];
    }

    std::uint32_t call_allocator(std::uint32_t alloc_fn) {
        this->call(0x16e3fbu, 0x16e3fdu, alloc_fn, [&](State &v) { route(v, alloc_fn, 0x16e3fbu, false); });
        this->at(0x16e3fdu);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }

    bool is_allocated(std::uint32_t ptr) {
        this->at(0x16e3ffu);
        this->flags.logic(ptr & ptr, 4);
        this->at(0x16e401u);
        return !this->flags.zf;
    }

    void push_allocator_and_name(std::uint32_t name_ptr) {
        this->push(0x16e407u, this->gp[edi]);
        this->push(0x16e408u, name_ptr);
    }

    void call_init_datum_array(std::uint32_t array_ptr, std::uint32_t, std::uint32_t align_shift) {
        this->push(0x16e40du, array_ptr);
        this->at(0x16e40eu);
        this->gp[ecx] = align_shift;
        this->call(0x16e410u, 0x16e415u, logic::kInitDatumArrayTarget,
                   [&](State &v) { route(v, logic::kInitDatumArrayTarget, 0x16e410u, false); });
    }

    std::uint32_t or_dynamic_flag(std::uint32_t old_flags) {
        return this->flags.logic((old_flags & 0xffu) | logic::kDynamicFlagBit, 1);
    }

    void finish(std::uint32_t array_ptr) {
        this->at(0x16e419u);
        this->gp[eax] = array_ptr;
        this->gp[esi] = this->pop(0x16e41bu);
        this->gp[ebp] = this->pop(0x16e41cu);
        this->gp[ebx] = this->pop(0x16e41du);
        this->ret(0x16e41eu, logic::kStackCleanupBytes);
        this->publish(0x16e41eu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_allocate_datum_array::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x16e3d0u, 0x16e41eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_allocate_datum_array_detail
