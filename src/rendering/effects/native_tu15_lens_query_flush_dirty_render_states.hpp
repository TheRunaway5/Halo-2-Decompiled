#pragma once
// Boundary adapter for D3D dirty render-state bitmask flush, 40B080.
#include "rendering/effects/native_tu15_lens_query_flush_dirty_render_states_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_lens_query_flush_dirty_render_states_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_lens_query_flush_dirty_render_states;
using Access = logic::lens_query_flush_dirty_render_states::Access;
using Outcome = logic::lens_query_flush_dirty_render_states::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LENS_QUERY_FLUSH_DIRTY_RENDER_STATES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LENS_QUERY_FLUSH_DIRTY_RENDER_STATES"); return v; }
enum Branch : unsigned { no_dirty_flushes, partial_flushes, all_eight_flushes, branch_count };
static_assert(unsigned(Outcome::all_eight_flushes) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Lens query flush dirty render states"}; return v; }

inline constexpr std::uint32_t sites[]{0x40b081u, 0x40b08bu, 0x40b0fau};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::dirty_flags_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::dirty_flags_r) this->gp[ebx] = v;
        else if (a == Access::device_ptr_r) this->gp[esi] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void push_ebx() { this->push(0x40b080u, this->gp[ebx]); }
    bool test_hi_byte_and_push_esi(std::uint32_t dirty, std::uint32_t mask) {
        this->flags.logic(((dirty >> 8u) & 0xffu) & mask, 1);
        this->push(0x40b08au, this->gp[esi]);
        return !this->flags.zf;
    }
    bool test_hi_byte(std::uint32_t dirty, std::uint32_t mask) {
        this->flags.logic(((dirty >> 8u) & 0xffu) & mask, 1);
        return !this->flags.zf;
    }
    bool test_lo_byte(std::uint32_t dirty, std::uint32_t mask) {
        this->flags.logic((dirty & 0xffu) & mask, 1);
        return !this->flags.zf;
    }
    bool test_u32_mask(std::uint32_t dirty, std::uint32_t mask) {
        this->flags.logic(dirty & mask, 4);
        return !this->flags.zf;
    }
    void call_shader() {
        this->call_routed(route, 0x40b093u, 0x40b098u, logic::kFlushShaderTarget);
    }
    std::uint32_t call_lights(std::uint32_t dirty, std::uint32_t dev) {
        this->push(0x40b09du, dirty);
        this->push(0x40b09eu, dev);
        this->call_routed(route, 0x40b09fu, 0x40b0a4u, logic::kFlushLightsTarget);
        this->gp[ebx] = this->gp[eax];
        return this->gp[ebx];
    }
    void call_vertex_state(std::uint32_t dev) {
        this->push(0x40b0abu, this->gp[edi]);
        this->gp[edi] = dev;
        this->call_routed(route, 0x40b0aeu, 0x40b0b3u, logic::kFlushVertexStateTarget);
        this->gp[edi] = this->pop(0x40b0b3u);
    }
    void call_textures(std::uint32_t dirty, std::uint32_t dev) {
        this->push(0x40b0b9u, dirty);
        this->push(0x40b0bau, dev);
        this->call_routed(route, 0x40b0bbu, 0x40b0c0u, logic::kFlushTexturesTarget);
    }
    void call_viewport(std::uint32_t dev) {
        this->gp[eax] = dev;
        this->call_routed(route, 0x40b0c7u, 0x40b0ccu, logic::kFlushViewportTarget);
    }
    void call_transform(std::uint32_t dev) {
        this->push(0x40b0d1u, dev);
        this->call_routed(route, 0x40b0d2u, 0x40b0d7u, logic::kFlushTransformTarget);
    }
    void call_combiner(std::uint32_t dirty, std::uint32_t dev) {
        this->push(0x40b0dfu, dirty);
        this->push(0x40b0e0u, dev);
        this->call_routed(route, 0x40b0e1u, 0x40b0e6u, logic::kFlushCombinerTarget);
    }
    void call_fog(std::uint32_t dirty, std::uint32_t dev) {
        this->push(0x40b0ebu, dev);
        this->gp[eax] = dirty;
        this->call_routed(route, 0x40b0eeu, 0x40b0f3u, logic::kFlushFogTarget);
    }
    std::uint32_t mask_retained_and_pop_esi(std::uint32_t dirty) {
        this->gp[ebx] = this->flags.logic(dirty & logic::kRetainedDirtyMask, 4);
        this->gp[esi] = this->pop(0x40b0f9u);
        return this->gp[ebx];
    }
    void finish() {
        this->gp[ebx] = this->pop(0x40b100u);
        this->ret(0x40b101u, 0u);
        this->publish(0x40b101u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::lens_query_flush_dirty_render_states::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x40b080u, 0x40b101u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_lens_query_flush_dirty_render_states_detail
