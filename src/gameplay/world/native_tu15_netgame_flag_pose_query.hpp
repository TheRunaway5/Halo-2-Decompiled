#pragma once
// Boundary adapter for scenario netgame flag position/facing query, 11EF30
// (native_tu15_netgame_flag_pose_query_systems.hpp).
// ABI: EAX = flag_index, ECX = out_pos_ptr (nullable), EDX = out_facing_ptr (nullable) -> RET 0.
// HALO2_REFERENCE_NETGAME_FLAG_POSE_QUERY=1 restores the translated body.
// HALO2_VERIFY_NETGAME_FLAG_POSE_QUERY=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/world/native_tu15_netgame_flag_pose_query_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_netgame_flag_pose_query_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_netgame_flag_pose_query;
using Access = logic::netgame_flag_pose_query::Access;
using Outcome = logic::netgame_flag_pose_query::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_NETGAME_FLAG_POSE_QUERY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_NETGAME_FLAG_POSE_QUERY"); return v; }
enum Branch : unsigned {
    neither,
    position_only,
    facing_only,
    position_and_facing,
    branch_count,
};
static_assert(unsigned(Outcome::position_and_facing) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Netgame flag pose query"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x11ef31u, // scenario_ptr_read
    0x11ef38u, // flags_ptr_read
    0x11ef49u, // pos_x_read
    0x11ef4bu, // pos_x_write
    0x11ef4du, // pos_y_read
    0x11ef50u, // pos_y_write
    0x11ef53u, // pos_z_read
    0x11ef56u, // pos_z_write
    0x11ef5fu, // facing_read
    0x11ef62u, // facing_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::facing_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }
    std::uint32_t edx_val() const { return this->gp[edx]; }

    void push_esi() { this->push(0x11ef30u, this->gp[esi]); }
    void push_edi() { this->push(0x11ef37u, this->gp[edi]); }
    std::uint32_t compute_flag_ptr(std::uint32_t flags, std::uint32_t shift) {
        this->gp[eax] = this->flags.shift(this->gp[eax], shift, 4);
        this->gp[eax] = this->flags.plus(this->gp[eax], flags, 4);
        return this->gp[eax];
    }
    bool test_pos_ptr() {
        this->flags.logic(this->gp[ecx] & this->gp[ecx], 4);
        return !this->flags.zf;
    }
    void set_esi(std::uint32_t p) { this->gp[esi] = p; }
    bool test_facing_ptr_and_pop() {
        this->flags.logic(this->gp[edx] & this->gp[edx], 4);
        this->gp[edi] = this->pop(0x11ef5bu);
        this->gp[esi] = this->pop(0x11ef5cu);
        return !this->flags.zf;
    }
    void finish() {
        this->ret(0x11ef64u, 0u);
        this->publish(0x11ef64u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == scenario_ptr_read || a == pos_z_read) this->gp[esi] = value;
        else if (a == flags_ptr_read || a == pos_x_read || a == pos_y_read) this->gp[edi] = value;
        else if (a == facing_read) this->gp[eax] = value;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::netgame_flag_pose_query::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x11ef30u, 0x11ef64u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_netgame_flag_pose_query_detail
