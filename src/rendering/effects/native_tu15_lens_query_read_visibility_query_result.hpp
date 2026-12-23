#pragma once
// Boundary adapter for D3D visibility query result readback, 402710.
#include "rendering/effects/native_tu15_lens_query_read_visibility_query_result_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_lens_query_read_visibility_query_result_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_lens_query_read_visibility_query_result;
using Access = logic::lens_query_read_visibility_query_result::Access;
using Outcome = logic::lens_query_read_visibility_query_result::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LENS_QUERY_READ_VISIBILITY_QUERY_RESULT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LENS_QUERY_READ_VISIBILITY_QUERY_RESULT"); return v; }
enum Branch : unsigned { incomplete_no_kick, incomplete_kicked, ready_count_only, ready_with_timestamp, branch_count };
static_assert(unsigned(Outcome::ready_with_timestamp) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Lens query read visibility query result"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x402710u, 0x402722u, 0x40272cu, 0x402737u, 0x402739u,
    0x402751u, 0x402754u, 0x402758u, 0x40275cu, 0x40275eu,
    0x402760u, 0x402763u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_ts_hi_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t timestamp_out_ptr() const { return this->gp[edx]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::device_ptr_r || a == Access::slot_count_r || a == Access::slot_ts_lo_r) this->gp[ecx] = v;
        else if (a == Access::page_ptr_r) this->gp[edi] = v;
        else if (a == Access::slot_sentinel_r || a == Access::arg_out_count_r) this->gp[esi] = v;
        else if (a == Access::slot_fence_r || a == Access::slot_ts_hi_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t enter_and_split_handle() {
        this->push(0x402716u, this->gp[esi]);
        this->gp[esi] = this->flags.right(this->gp[eax], 8u, 4, false);
        this->gp[eax] = this->flags.logic(this->gp[eax] & 0xffu, 4);
        this->push(0x402721u, this->gp[edi]);
        return this->gp[esi];
    }
    std::uint32_t shift_slot_index() {
        this->gp[eax] = this->flags.shift(this->gp[eax], 4u, 4);
        return this->gp[eax];
    }
    std::uint32_t finish_slot_ptr(std::uint32_t off, std::uint32_t page) {
        this->gp[eax] = this->flags.plus(off, page, 4);
        return this->gp[eax];
    }
    bool is_incomplete(std::uint32_t sentinel) {
        this->flags.minus(sentinel, 0xffffffffu, 4);
        return this->flags.zf;
    }
    bool fences_equal(std::uint32_t sf, std::uint32_t df) {
        this->flags.minus(sf, df, 4);
        return this->flags.zf;
    }
    void kick_push_buffer() {
        this->push(0x40273eu, 0u);
        this->call_routed(route, 0x402740u, 0x402745u, logic::kKickPushBufferTarget);
    }
    void epilog_incomplete() {
        this->gp[edi] = this->pop(0x402745u);
        this->gp[eax] = logic::kD3dErrTestIncomplete;
        this->gp[esi] = this->pop(0x40274bu);
        this->ret(0x40274cu, 4u);
        this->publish(0x40274cu);
    }
    bool has_timestamp_out() {
        this->flags.logic(this->gp[edx] & this->gp[edx], 4);
        return !this->flags.zf;
    }
    void epilog_ready() {
        this->gp[edi] = this->pop(0x402766u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[esi] = this->pop(0x402769u);
        this->ret(0x40276au, 4u);
        this->publish(0x40276au);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::lens_query_read_visibility_query_result::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x402710u, 0x40276au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_lens_query_read_visibility_query_result_detail
