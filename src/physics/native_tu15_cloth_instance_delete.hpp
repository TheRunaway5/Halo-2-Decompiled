#pragma once
// Boundary adapter for cloth instance deleter, 1190D0
// (native_tu15_cloth_instance_delete_systems.hpp).
// ABI: [ESP+4] = cloth_handle -> RET 4.
// HALO2_REFERENCE_CLOTH_INSTANCE_DELETE=1 restores the translated body.
// HALO2_VERIFY_CLOTH_INSTANCE_DELETE=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_cloth_instance_delete_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_cloth_instance_delete_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_cloth_instance_delete;
using Access = logic::cloth_instance_delete::Access;
using Outcome = logic::cloth_instance_delete::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CLOTH_INSTANCE_DELETE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CLOTH_INSTANCE_DELETE"); return v; }
enum Branch : unsigned {
    deleted,
    branch_count,
};
static_assert(unsigned(Outcome::deleted) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Cloth instance delete"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1190d0u, // arg_cloth_handle_read
    0x1190d4u, // cloth_table_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::cloth_table_read) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }

    void call_free(std::uint32_t target) { this->call_routed(route, 0x1190dau, 0x1190dfu, target); }
    void finish(std::uint32_t ret_pop) {
        this->ret(0x1190dfu, ret_pop);
        this->publish(0x1190dfu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arg_cloth_handle_read) this->gp[eax] = value;
        else if (a == cloth_table_read) this->gp[edx] = value;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::cloth_instance_delete::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1190d0u, 0x1190dfu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_cloth_instance_delete_detail
