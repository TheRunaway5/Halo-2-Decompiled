#pragma once
// Boundary adapter for biped active-mode deactivation guard, E7790
// (native_tu15_biped_active_mode_guard_systems.hpp).
// ABI: EAX = unit_datum -> AL = bool (RET 0) or tail-dispatch 0xE65A0.
// HALO2_REFERENCE_BIPED_ACTIVE_MODE_GUARD=1 restores the translated body.
// HALO2_VERIFY_BIPED_ACTIVE_MODE_GUARD=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/native_tu15_biped_active_mode_guard_systems.hpp"

namespace halo2::native_biped_active_mode_guard_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_biped_active_mode_guard;
using Access = logic::biped_active_mode_guard::Access;
using Outcome = logic::biped_active_mode_guard::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_BIPED_ACTIVE_MODE_GUARD"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_BIPED_ACTIVE_MODE_GUARD"); return v; }
enum Branch : unsigned { forwarded_active_mode, inactive_mode_false, branch_count };
static_assert(unsigned(Outcome::inactive_mode_false) == Branch::inactive_mode_false);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Biped active mode guard"}; return v; }

inline constexpr std::uint32_t sites[]{ 0xe7792u, 0xe7798u, 0xe77a6u, 0xe77aau };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::biped_mode_read) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    bool did_tail_enter = false;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_child(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_ebx_esi() {
        this->push(0xe7790u, this->gp[ebx]);
        this->push(0xe7791u, this->gp[esi]);
    }

    std::uint32_t compute_obj_triple(std::uint32_t unit_datum) {
        auto &gp = this->gp;
        gp[ecx] = unit_datum;
        gp[ecx] = this->flags.logic(gp[ecx] & 0xffffu, 4);
        gp[ecx] = gp[ecx] + gp[ecx] * 2u;
        return gp[ecx];
    }

    bool check_active_mode_and_restore(std::uint32_t mode) {
        auto &gp = this->gp;
        set_low_byte(gp[edx], this->flags.logic((gp[edx] & 0xffu) ^ (gp[edx] & 0xffu), 1));
        gp[esi] = this->pop(0xe77b2u);
        this->flags.minus(mode & 0xffu, logic::active_biped_mode, 1);
        gp[ebx] = this->pop(0xe77b6u);
        return this->flags.zf;
    }

    void tail_enter_active_check() {
        did_tail_enter = true;
        this->reached(Branch::forwarded_active_mode);
        this->at(0xe77b9u);
        this->enter(logic::active_motion_check_target,
                    [&](State &st) { dispatch_child(st, logic::active_motion_check_target, 0xe77b9u, true); });
    }

    void finish_false() {
        set_low_byte(this->gp[eax], this->gp[edx] & 0xffu);
        this->ret(0xe77c0u, 0u);
        this->publish(0xe77c0u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case objects_array_ptr:
        case objects_data_ptr:
            gp[esi] = v;
            break;
        case object_ptr_read:
            gp[ecx] = v;
            break;
        case biped_mode_read:
            set_low_byte(gp[ebx], v);
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::biped_active_mode_guard::run(memory, *this, this->gp[eax]);
        if (!did_tail_enter) {
            this->reached(unsigned(outcome));
        }
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch_child) {
    return run_owner(s, 0xe7790u, 0xe77c0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch>(v, c, t, dispatch_child);
        });
}
} // namespace halo2::native_biped_active_mode_guard_detail
