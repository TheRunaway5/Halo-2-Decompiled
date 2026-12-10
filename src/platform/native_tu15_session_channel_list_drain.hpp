#pragma once
// Boundary adapter for session channel list drain, 6C1C0
// (native_tu15_session_channel_list_drain_systems.hpp).
// ABI: void ([ESP+4] = session) -> RET 4.
// HALO2_REFERENCE_SESSION_CHANNEL_LIST_DRAIN=1 restores the translated body.
// HALO2_VERIFY_SESSION_CHANNEL_LIST_DRAIN=1 records the native run and replays
// the unmodified translated body against it.
#include "platform/native_tu15_session_channel_list_drain_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_session_channel_list_drain_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_session_channel_list_drain;
using Access = logic::session_channel_list_drain::Access;
using Outcome = logic::session_channel_list_drain::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SESSION_CHANNEL_LIST_DRAIN"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SESSION_CHANNEL_LIST_DRAIN"); return v; }
enum Branch : unsigned { empty_list, drained_with_reset, drained_without_reset, branch_count };
static_assert(unsigned(Outcome::drained_without_reset) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Session channel list drain"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x6c1c1u, // arg_session_read
    0x6c1c6u, // list_head_read
    0x6c1d4u, // manager_query_read
    0x6c1d9u, // interface_query_read
    0x6c1dbu, // vtable_query_read
    0x6c1ddu, // next_node_read
    0x6c1e9u, // vtable_query_fn_read
    0x6c1f0u, // stack_arg_reset_write
    0x6c1f8u, // manager_release_read
    0x6c1feu, // interface_release_read
    0x6c200u, // vtable_release_read
    0x6c205u, // vtable_release_fn_read
    0x6c207u, // manager_count_read
    0x6c20du, // manager_count_write
    0x6c219u, // list_head_clear
    0x6c21fu, // list_tail_clear
    0x6c225u, // list_count_clear
    0x6c22bu, // active_handle_reset
    0x6c235u, // field_1210_clear
};

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void save_ebp() { this->push(0x6c1c0u, this->gp[ebp]); }
    void save_esi() { this->push(0x6c1c5u, this->gp[esi]); }
    void save_ebx_edi() {
        this->push(0x6c1d2u, this->gp[ebx]);
        this->push(0x6c1d3u, this->gp[edi]);
    }
    std::uint32_t current_esp() const { return this->gp[esp]; }
    std::uint32_t manager_ptr() const { return this->gp[edi]; }
    std::uint32_t session_ptr() const { return this->gp[ebp]; }
    std::uint32_t zero_reg() const { return this->gp[eax]; }

    bool clear_eax_and_check_head_null(std::uint32_t head) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->flags.minus(head, this->gp[eax], 4);
        return this->flags.zf;
    }

    void push_query_args(std::uint32_t node) {
        this->gp[eax] = this->gp[esp] + 0x14u;
        this->push(0x6c1e7u, this->gp[eax]);
        this->push(0x6c1e8u, node);
    }

    void call_vtable_query(std::uint32_t target) {
        this->call_routed(route, 0x6c1e9u, 0x6c1ecu, target);
    }

    bool is_query_result_zero() {
        const std::uint8_t al = static_cast<std::uint8_t>(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return this->flags.zf;
    }

    void push_release_args(std::uint32_t sentinel) {
        this->push(0x6c202u, sentinel);
        this->push(0x6c204u, this->gp[esi]);
    }

    void call_vtable_release(std::uint32_t target) {
        this->call_routed(route, 0x6c205u, 0x6c207u, target);
    }

    struct StepResult {
        std::uint32_t decremented_count;
        bool has_next;
    };

    StepResult decrement_count_and_test_next(std::uint32_t count) {
        this->gp[ecx] = this->flags.increment(count, 4, true);
        this->flags.logic(this->gp[ebx] & this->gp[ebx], 4);
        return {this->gp[ecx], !this->flags.zf};
    }

    std::uint32_t advance_to_next_node() {
        this->gp[esi] = this->gp[ebx];
        return this->gp[esi];
    }

    void restore_ebx_edi_and_clear_eax() {
        this->gp[edi] = this->pop(0x6c214u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ebx] = this->pop(0x6c217u);
    }

    void restore_esi() {
        this->gp[esi] = this->pop(0x6c218u);
    }

    void finish() {
        this->gp[ebp] = this->pop(0x6c23bu);
        this->ret(0x6c23cu, 4u);
        this->publish(0x6c23cu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arg_session_read) this->gp[ebp] = value;
        else if (a == list_head_read) this->gp[esi] = value;
        else if (a == manager_query_read) this->gp[eax] = value;
        else if (a == interface_query_read || a == interface_release_read || a == manager_count_read) this->gp[ecx] = value;
        else if (a == vtable_query_read || a == vtable_release_read) this->gp[edx] = value;
        else if (a == next_node_read) this->gp[ebx] = value;
        else if (a == manager_release_read) this->gp[edi] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::session_channel_list_drain::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x6c1c0u, 0x6c23cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_session_channel_list_drain_detail
