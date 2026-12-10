#pragma once
// Boundary adapter for unit cinematic animation-graph sync, 1118C0
// (native_tu15_unit_cinematic_graph_sync_systems.hpp).
// ABI: EBX = unit_datum (RET 0); dispatches 0x1D3380 and calls direct run_111940.
// HALO2_REFERENCE_UNIT_CINEMATIC_GRAPH_SYNC=1 restores the translated body.
// HALO2_VERIFY_UNIT_CINEMATIC_GRAPH_SYNC=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_unit_cinematic_graph_sync_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_unit_cinematic_graph_sync_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_unit_cinematic_graph_sync;
using Access = logic::unit_cinematic_graph_sync::Access;
using Outcome = logic::unit_cinematic_graph_sync::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_CINEMATIC_GRAPH_SYNC"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_CINEMATIC_GRAPH_SYNC"); return v; }
enum Branch : unsigned { graph_matched, graph_reset, branch_count };
static_assert(unsigned(Outcome::graph_reset) == Branch::graph_reset);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit cinematic graph sync"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1118c0u, 0x1118c6u, 0x1118d3u, 0x1118d7u, 0x1118d9u, 0x1118e6u,
    0x1118f0u, 0x1118f5u, 0x111901u, 0x111905u, 0x111908u, 0x111911u,
    0x111916u, 0x11191bu, 0x111929u, 0x11192cu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot_78_reset_write) + 1u);

template<class State, class Dispatch, class ResetChild> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    ResetChild &reset_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d, ResetChild &rc)
        : Port<State>(s, c, t, {}), dispatch_child(d), reset_child(rc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t compute_obj_triple(std::uint32_t unit_datum) {
        auto &gp = this->gp;
        gp[eax] = unit_datum;
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        return gp[eax];
    }

    std::uint32_t mask_ecx_push_esi(std::uint32_t obj_tag) {
        this->gp[ecx] = this->flags.logic(obj_tag & 0xffffu, 4);
        this->push(0x1118e5u, this->gp[esi]);
        return this->gp[ecx];
    }

    std::uint32_t shl4_ecx(std::uint32_t v) {
        this->gp[ecx] = this->flags.shift(v, 4u, 4);
        return this->gp[ecx];
    }

    void push_edi() { this->push(0x1118f4u, this->gp[edi]); }

    std::uint32_t compute_model_tag_off(std::uint32_t model_tag) {
        auto &gp = this->gp;
        gp[edi] = this->flags.logic(model_tag & 0xffffu, 4);
        gp[edi] = this->flags.shift(gp[edi], 4u, 4);
        return gp[edi];
    }

    std::uint32_t add_esi(std::uint32_t anim_off, std::uint32_t obj) {
        this->gp[esi] = this->flags.plus(anim_off, obj, 4);
        return this->gp[esi];
    }

    bool cmp_graphs_equal(std::uint32_t cur_graph, std::uint32_t model_graph) {
        this->flags.minus(cur_graph, model_graph, 4);
        return this->flags.zf;
    }

    void call_anim_graph_init() {
        this->push(0x11191eu, 1u);
        this->call(0x111920u, 0x111925u, logic::anim_graph_init_target,
                   [&](State &st) { dispatch_child(st, logic::anim_graph_init_target, 0x111920u, false); });
    }

    std::uint32_t prepare_reset_and_push_unit(std::uint32_t unit_datum) {
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::invalid_datum, 4);
        this->push(0x111928u, unit_datum);
        return this->gp[eax];
    }

    void call_cinematic_reset() {
        this->call(0x11192fu, 0x111934u, logic::cinematic_reset_target, reset_child);
    }

    void finish() {
        this->gp[edi] = this->pop(0x111934u);
        this->gp[esi] = this->pop(0x111935u);
        this->ret(0x111936u, 0u);
        this->publish(0x111936u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case objects_array_ptr:
        case obj_tag_datum_read:
        case obj_def_ptr_read:
            gp[ecx] = v;
            break;
        case objects_data_ptr:
        case tag_instances_ptr:
        case model_def_ptr_read:
        case model_tag_reload:
            gp[edx] = v;
            break;
        case object_ptr_read:
            gp[eax] = v;
            break;
        case anim_sub_off_read:
            gp[esi] = logic::widen16(v);
            break;
        case model_tag_datum_read:
        case model_anim_graph_read:
            gp[edi] = v;
            break;
        case cin_sub_off_read:
            gp[edx] = logic::widen16(v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_cinematic_graph_sync::run(memory, *this, this->gp[ebx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch, class ResetChild>
bool bridge(State &s, Reference reference, Dispatch dispatch_child, ResetChild reset_child) {
    return run_owner(s, 0x1118c0u, 0x111936u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch, ResetChild>(v, c, t, dispatch_child, reset_child);
        });
}
} // namespace halo2::native_unit_cinematic_graph_sync_detail
