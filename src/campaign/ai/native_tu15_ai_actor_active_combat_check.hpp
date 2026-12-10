#pragma once
// Boundary adapter for AI actor active-combat check, 1EA090
// (native_tu15_ai_actor_active_combat_check_systems.hpp).
// Register arg: ECX = actor_handle; returns AL (bool); RET 0.
// Direct child: 1AFBD0 (EDI = 0x38, returns AX).
// HALO2_REFERENCE_AI_ACTOR_ACTIVE_COMBAT_CHECK=1 restores the translated body.
// HALO2_VERIFY_AI_ACTOR_ACTIVE_COMBAT_CHECK=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_actor_active_combat_check_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <iterator>

namespace halo2::native_ai_actor_active_combat_check_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_ai_actor_active_combat_check;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_ACTOR_ACTIVE_COMBAT_CHECK");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_ACTOR_ACTIVE_COMBAT_CHECK");
    return value;
}

enum Branch : unsigned {
    actor_inactive,
    combat_status_le_two,
    timer_exceeds_window,
    query_invalid_true,
    query_valid_false,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI actor active combat check"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x1ea090u, 0x1ea0a5u, 0x1ea0a8u, 0x1ea0b4u, 0x1ea0beu, 0x1ea0c4u, 0x1ea0c8u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

template<class State, class QueryChild>
struct Adapter : Port<State> {
    QueryChild &query_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, QueryChild &query_in)
        : Port<State>(state, cursor, trace, {}), query_child(query_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case actors_array_load:
        case game_time_ptr_load:
            gp[edx] = value;
            break;
        case actors_data_load:
            gp[edi] = value;
            break;
        case actor_active_load:
            gp[edx] = (gp[edx] & 0xffffff00u) | (value & 0xffu);
            break;
        case game_time_rate_load:
            gp[edx] = sextend16(value);
            break;
        case actor_combat_timer_load:
            gp[eax] = sextend16(value);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t scale_actor_and_save() {
        auto &gp = this->gp;
        gp[eax] = gp[ecx];
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = this->flags.product(gp[eax], logic::actor_stride);
        this->push(0x1ea0a3u, gp[ebx]);
        this->push(0x1ea0a4u, gp[edi]);
        return gp[eax];
    }

    std::uint32_t add_actor_base_and_test_active(std::uint32_t off, std::uint32_t data, std::uint32_t active) {
        auto &gp = this->gp;
        gp[eax] = this->flags.plus(off, data, 4);
        this->flags.logic(active & 0xffu, 1);
        gp[ebx] = (gp[ebx] & 0xffffff00u) | 0x01u;
        return gp[eax];
    }

    bool is_actor_active() {
        if (this->flags.zf) {
            this->reached(Branch::actor_inactive);
            return false;
        }
        return true;
    }

    bool combat_status_above_min(std::uint32_t status) {
        this->flags.minus(status & 0xffffu, logic::min_combat_status, 2);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::combat_status_le_two);
            return false;
        }
        return true;
    }

    std::uint32_t sextend_tick_rate(std::uint32_t) const { return this->gp[edx]; }
    std::uint32_t sextend_combat_timer(std::uint32_t) const { return this->gp[eax]; }

    bool timer_within_window(std::uint32_t timer, std::uint32_t tick_rate) {
        auto &gp = this->gp;
        gp[edx] = tick_rate + tick_rate * 4u;
        gp[edx] = this->flags.shift(gp[edx], 2u, 4);
        this->flags.minus(timer, gp[edx], 4);
        if (!this->flags.zf && (this->flags.sf == this->flags.of)) {
            this->reached(Branch::timer_exceeds_window);
            return false;
        }
        return true;
    }

    bool call_behavior_query_is_invalid() {
        this->gp[edi] = logic::behavior_query_id;
        this->call(0x1ea0deu, 0x1ea0e3u, 0x1afbd0u, query_child);
        this->flags.minus(this->gp[eax] & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::query_invalid_true);
            return true;
        }
        this->reached(Branch::query_valid_false);
        return false;
    }

    void finish_false() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x1ea0e9u);
        gp[eax] = (gp[eax] & 0xffffff00u) | this->flags.logic(0u, 1);
        gp[ebx] = this->pop(0x1ea0ecu);
        this->ret(0x1ea0edu, 0u);
        this->publish(0x1ea0edu);
    }

    void finish_true() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x1ea0eeu);
        gp[eax] = (gp[eax] & 0xffffff00u) | (gp[ebx] & 0xffu);
        gp[ebx] = this->pop(0x1ea0f1u);
        this->ret(0x1ea0f2u, 0u);
        this->publish(0x1ea0f2u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::check_actor_active_combat(memory, *this);
    }
};

template<class State, class Reference, class QueryChild>
bool bridge(State &s, Reference reference, QueryChild query_child) {
    return run_owner(s, 0x1ea090u, 0x1ea0f2u, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, QueryChild>{v, cursor, trace, query_child};
        });
}

} // namespace halo2::native_ai_actor_active_combat_check_detail
