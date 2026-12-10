#pragma once
// Boundary adapter for AI prop actor list check, 20A5D0
// (native_tu15_ai_prop_actor_check_systems.hpp).
// Register args: ECX = prop_handle, EBX = query context; RET 4.
// Direct child: 1E9560 (EAX = actor_handle, [esp+4] = query context, RET 4).
// HALO2_REFERENCE_AI_PROP_ACTOR_CHECK=1 restores the translated body.
// HALO2_VERIFY_AI_PROP_ACTOR_CHECK=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_prop_actor_check_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <iterator>

namespace halo2::native_ai_prop_actor_check_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_ai_prop_actor_check;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_PROP_ACTOR_CHECK");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_PROP_ACTOR_CHECK");
    return value;
}

enum Branch : unsigned {
    empty_actors,
    enter_actors,
    actor_matched,
    actor_unmatched,
    next_actor_continue,
    next_actor_done,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI prop actor check"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x20a5d0u, 0x20a5d6u, 0x20a5e5u,
    0x20a5f1u, 0x20a600u, 0x20a61fu,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline void set_low_byte(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffffff00u) | (value & 0xffu);
}

template<class State, class Child>
struct Adapter : Port<State> {
    Child &query_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Child &child_in)
        : Port<State>(state, cursor, trace, {}), query_child(child_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case props_ptr:
        case props_data:
            gp[edx] = value;
            break;
        case first_actor_load:
        case next_actor_load:
            gp[ecx] = value;
            break;
        case actors_ptr:
            gp[edi] = value;
            break;
        case actors_data:
            gp[eax] = value;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t scale_prop_offset() {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(gp[ecx] & 0xffffu, 4);
        gp[ecx] = this->flags.product(gp[ecx], logic::prop_stride);
        return gp[ecx];
    }

    bool has_actor(std::uint32_t actor_handle) {
        auto &gp = this->gp;
        set_low_byte(gp[eax], this->flags.logic((gp[eax] & 0xffu) ^ (gp[eax] & 0xffu), 1));
        this->flags.minus(actor_handle, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::empty_actors);
            return false;
        }
        this->reached(Branch::enter_actors);
        return true;
    }

    void save_edi() { this->push(0x20a5f0u, this->gp[edi]); }
    void save_esi() { this->push(0x20a5f7u, this->gp[esi]); }

    std::uint32_t compute_actor_ptr(std::uint32_t actor_handle, std::uint32_t actors_base) {
        auto &gp = this->gp;
        gp[esi] = actor_handle;
        gp[esi] = this->flags.logic(gp[esi] & 0xffffu, 4);
        gp[esi] = this->flags.product(gp[esi], logic::actor_stride);
        gp[esi] = this->flags.plus(gp[esi], actors_base, 4);
        return gp[esi];
    }

    void query_actor(std::uint32_t actor_handle) {
        this->push(0x20a613u, this->gp[ebx]);
        this->gp[eax] = actor_handle;
        this->call(0x20a616u, 0x20a61bu, 0x1e9560u, query_child);
    }

    bool actor_matched() {
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (!this->flags.zf) {
            this->reached(Branch::actor_matched);
            return true;
        }
        this->reached(Branch::actor_unmatched);
        return false;
    }

    bool more_actors(std::uint32_t next_actor) {
        this->flags.minus(next_actor, logic::invalid_handle, 4);
        if (!this->flags.zf) {
            this->reached(Branch::next_actor_continue);
            return true;
        }
        this->reached(Branch::next_actor_done);
        return false;
    }

    void finish_loop() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x20a627u);
        gp[edi] = this->pop(0x20a628u);
        finish_early();
    }

    void finish_early() {
        this->ret(0x20a629u, 4u);
        this->publish(0x20a629u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::check_prop_actors(memory, *this);
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child query_child) {
    return run_owner(s, 0x20a5d0u, 0x20a629u, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Child>{v, cursor, trace, query_child};
        });
}

} // namespace halo2::native_ai_prop_actor_check_detail
