#pragma once
// Boundary adapter for Havok constraint instance allocator/ctor, 2FBB70
// (native_tu15_havok_constraint_instance_alloc_systems.hpp).
// ABI: [ESP+0x10 post-alloc] = owner -> EAX = newly constructed instance (RET 0).
// HALO2_REFERENCE_HAVOK_CONSTRAINT_INSTANCE_ALLOC=1 restores the translated body.
// HALO2_VERIFY_HAVOK_CONSTRAINT_INSTANCE_ALLOC=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/native_tu15_havok_constraint_instance_alloc_systems.hpp"

namespace halo2::native_havok_constraint_instance_alloc_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_constraint_instance_alloc;
using Access = logic::havok_constraint_instance_alloc::Access;
using Outcome = logic::havok_constraint_instance_alloc::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_CONSTRAINT_INSTANCE_ALLOC"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_CONSTRAINT_INSTANCE_ALLOC"); return v; }
enum Branch : unsigned { allocated_and_constructed, branch_count };
static_assert(unsigned(Outcome::allocated_and_constructed) == Branch::allocated_and_constructed);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok constraint instance alloc"}; return v; }

template<class State, class Route> struct Adapter : Port<State> {
    Route route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::allocator_ptr_read: return 0x2fbb70u;
        case Access::allocator_vtable_read: return 0x2fbb76u;
        case Access::allocator_alloc_fn_read: return 0x2fbb7cu;
        case Access::owner_arg_read: return 0x2fbb7fu;
        case Access::size_word_write: return 0x2fbb83u;
        case Access::owner_ptr_write: return 0x2fbb89u;
        case Access::handle_index_write: return 0x2fbb8cu;
        case Access::vtable_write: return 0x2fbb92u;
        }
        return 0x2fbb70u;
    }

    void push_alloc_args(std::uint32_t tag, std::uint32_t size) {
        this->push(0x2fbb78u, tag);
        this->push(0x2fbb7au, size);
    }

    std::uint32_t call_alloc(std::uint32_t fn) {
        this->call_routed(route, 0x2fbb7cu, 0x2fbb7fu, fn);
        return this->gp[eax];
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::allocator_ptr_read: this->gp[ecx] = value; break;
        case Access::allocator_vtable_read: this->gp[eax] = value; break;
        case Access::owner_arg_read: this->gp[ecx] = value; break;
        default: break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->ret(0x2fbb98u, 0u);
        this->publish(0x2fbb98u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::havok_constraint_instance_alloc::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x2fbb70u, 0x2fbb98u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_havok_constraint_instance_alloc_detail
