#pragma once
// Boundary adapter for Havok rigid-body constraint detach helper, 315D10
// (native_tu15_havok_body_detach_constraint_systems.hpp).
// ABI: ECX = rigid_body, [ESP+4] = constraint_ptr -> void (RET 4 or tail 0x316DC0).
// HALO2_REFERENCE_HAVOK_BODY_DETACH_CONSTRAINT=1 restores the translated body.
// HALO2_VERIFY_HAVOK_BODY_DETACH_CONSTRAINT=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/native_tu15_havok_body_detach_constraint_systems.hpp"

namespace halo2::native_havok_body_detach_constraint_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_body_detach_constraint;
using Access = logic::havok_body_detach_constraint::Access;
using Outcome = logic::havok_body_detach_constraint::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_BODY_DETACH_CONSTRAINT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_BODY_DETACH_CONSTRAINT"); return v; }
enum Branch : unsigned {
    found_no_world,
    found_notified_world,
    not_found_no_world,
    not_found_notified_world,
    branch_count
};
static_assert(unsigned(Outcome::not_found_notified_world) == Branch::not_found_notified_world);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok body detach constraint"}; return v; }

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::count_read: return 0x315d11u;
        case Access::array_ptr_search_read: return 0x315d1eu;
        case Access::arg_target_read: return 0x315d24u;
        case Access::slot_ptr_read: return 0x315d28u;
        case Access::array_ptr_clear_read: return 0x315d37u;
        case Access::slot_clear_write: return 0x315d3eu;
        case Access::world_ptr_read: return 0x315d45u;
        case Access::tail_arg_write: return 0x315d4du;
        }
        return 0x315d10u;
    }

    void push_esi() { this->push(0x315d10u, this->gp[esi]); }

    bool zero_idx_test_count_and_push_edi(std::uint32_t count) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->flags.logic(count & count, 4);
        this->push(0x315d1bu, this->gp[edi]);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    bool entry_matches(std::uint32_t entry, std::uint32_t target) {
        this->flags.minus(entry, target, 4);
        return this->flags.zf;
    }

    bool advance_search(std::uint32_t &idx, std::uint32_t &cursor, std::uint32_t count) {
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        this->gp[edx] = this->flags.plus(this->gp[edx], 4u, 4);
        idx = this->gp[eax];
        cursor = this->gp[edx];
        this->flags.minus(this->gp[eax], count, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t set_not_found(std::uint32_t neg1) {
        this->gp[eax] = this->flags.logic(this->gp[eax] | neg1, 4);
        return this->gp[eax];
    }

    void pop_edi() { this->gp[edi] = this->pop(0x315d3du); }

    bool test_world_and_pop_esi(std::uint32_t world) {
        this->flags.logic(world & world, 4);
        this->gp[esi] = this->pop(0x315d4au);
        return !this->flags.zf;
    }

    void tail_notify_world(std::uint32_t world, std::uint32_t target) {
        this->gp[ecx] = world;
        this->at(0x315d53u);
        this->enter(target, [&](State &v) { dispatch_fn(v, target, 0x315d53u, true); });
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::count_read: this->gp[esi] = value; break;
        case Access::array_ptr_search_read: this->gp[edx] = value; break;
        case Access::arg_target_read: this->gp[edi] = value; break;
        case Access::array_ptr_clear_read: this->gp[edx] = value; break;
        case Access::world_ptr_read: this->gp[eax] = value; break;
        default: break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish_no_world(std::uint32_t cleanup_bytes) {
        this->ret(0x315d58u, cleanup_bytes);
        this->publish(0x315d58u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::havok_body_detach_constraint::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch_fn) {
    return run_owner(s, 0x315d10u, 0x315d58u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch>(v, c, t, dispatch_fn);
        });
}
} // namespace halo2::native_havok_body_detach_constraint_detail
