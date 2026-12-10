#pragma once
// Boundary adapter for object looping sound detach, 218190
// (native_tu15_object_looping_sound_detach_systems.hpp).
// ABI: EAX = object_handle, EDI = looping_sound_datum -> void (RET 0).
// HALO2_REFERENCE_OBJECT_LOOPING_SOUND_DETACH=1 restores the translated body.
// HALO2_VERIFY_OBJECT_LOOPING_SOUND_DETACH=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/objects/native_tu15_object_looping_sound_detach_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_object_looping_sound_detach_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_looping_sound_detach;
using Access = logic::object_looping_sound_detach::Access;
using Outcome = logic::object_looping_sound_detach::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOPING_SOUND_DETACH"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBJECT_LOOPING_SOUND_DETACH"); return v; }
enum Branch : unsigned {
    invalid_datum_return,
    primary_no_release,
    primary_with_release,
    secondary_mark_and_prune,
    branch_count,
};
static_assert(unsigned(Outcome::secondary_mark_and_prune) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object looping sound detach"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x218199u, // obj_table_ptr_read
    0x21819fu, // obj_table_data_read
    0x2181aau, // obj_header_ptr_read
    0x2181aeu, // obj_cluster_hint_read
    0x2181bbu, // sound_table_ptr_read
    0x2181c4u, // clusters_base_read
    0x2181dcu, // sound_table_data_read
    0x2181e1u, // entry_secondary_flag_read
    0x2181e8u, // entry_active_secondary_read
    0x2181efu, // entry_object_handle_read
    0x218212u, // entry_mark_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::entry_mark_write) + 1u);

template<class State, class Route, class MarkChain, class PruneChain> struct Adapter : Port<State> {
    Route route;
    MarkChain mark_chain;
    PruneChain prune_chain;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r, MarkChain mc, PruneChain pc)
        : Port<State>(s, c, t, {}), route(r), mark_chain(mc), prune_chain(pc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t sound_datum() const { return this->gp[edi]; }
    std::uint32_t object_handle() const { return this->gp[eax]; }

    bool is_invalid_datum(std::uint32_t datum) {
        this->flags.minus(datum, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    std::uint32_t compute_obj_index_x3(std::uint32_t handle) {
        std::uint32_t idx = this->flags.logic(handle & logic::handle_index_mask, 4);
        idx = idx + idx * 2u;
        this->gp[eax] = idx;
        return idx;
    }

    void push_esi_and_call_cluster_lookup(std::uint32_t target) {
        this->push(0x2181b5u, this->gp[esi]);
        this->call_routed(route, 0x2181b6u, 0x2181bbu, target);
    }

    std::uint32_t sext_cluster_index() {
        const std::uint32_t sext = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(this->gp[eax]))));
        this->gp[esi] = sext;
        return sext;
    }

    std::uint32_t compute_cluster_and_entry_offsets(std::uint32_t cluster_idx_sext, std::uint32_t clusters_base) {
        std::uint32_t cluster_off = this->flags.product(cluster_idx_sext, logic::cluster_stride);
        std::uint32_t entry_off = this->flags.logic(this->gp[edi] & logic::handle_index_mask, 4);
        entry_off = this->flags.product(entry_off, logic::entry_stride);
        this->gp[ecx] = entry_off;
        this->gp[esi] = this->flags.plus(cluster_off, clusters_base, 4);
        return entry_off;
    }

    std::uint32_t add_entry_base(std::uint32_t entries_base, std::uint32_t entry_off) {
        this->gp[eax] = this->flags.plus(entries_base, entry_off, 4);
        return this->gp[eax];
    }

    bool is_nonzero_byte(std::uint8_t v) {
        this->flags.logic(v & v, 1);
        return !this->flags.zf;
    }

    bool is_nonzero_dword(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    void call_sound_release(std::uint32_t ctx_ptr, std::uint32_t owner_obj, std::uint32_t target) {
        this->gp[ecx] = ctx_ptr;
        this->push(0x2181f5u, ctx_ptr);
        this->push(0x2181f6u, owner_obj);
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::invalid_datum, 4);
        this->gp[edx] = this->flags.logic(this->gp[edx] | logic::invalid_datum, 4);
        this->call_routed(route, 0x2181fdu, 0x218202u, target);
    }

    void call_mark_and_prune_primary(std::uint32_t mark_target, std::uint32_t prune_target) {
        this->gp[eax] = this->gp[edi];
        this->call(0x218204u, 0x218209u, mark_target, mark_chain);
        this->push(0x218209u, this->gp[esi]);
        this->call(0x21820au, 0x21820fu, prune_target, prune_chain);
    }

    void push_cluster_ptr_secondary() {
        this->push(0x218211u, this->gp[esi]);
    }

    void call_prune_secondary(std::uint32_t prune_target) {
        this->call(0x218216u, 0x21821bu, prune_target, prune_chain);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == obj_table_ptr_read || a == entry_active_secondary_read) this->gp[ecx] = value;
        else if (a == obj_table_data_read || a == sound_table_ptr_read || a == entry_object_handle_read)
            this->gp[edx] = value;
        else if (a == obj_header_ptr_read || a == clusters_base_read || a == sound_table_data_read)
            this->gp[eax] = value;
        else if (a == obj_cluster_hint_read)
            this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == entry_secondary_flag_read)
            this->gp[ecx] = (this->gp[ecx] & 0xffffff00u) | (value & 0xffu);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish_early() {
        this->ret(0x21821cu, 0u);
        this->publish(0x21821cu);
    }

    void finish_after_esi_primary() {
        this->gp[esi] = this->pop(0x21820fu);
        this->ret(0x218210u, 0u);
        this->publish(0x218210u);
    }

    void finish_after_esi_secondary() {
        this->gp[esi] = this->pop(0x21821bu);
        this->ret(0x21821cu, 0u);
        this->publish(0x21821cu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::object_looping_sound_detach::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class MarkChain, class PruneChain>
bool bridge(State &s, Reference reference, Route route, MarkChain mark_chain, PruneChain prune_chain) {
    return run_owner(s, 0x218190u, 0x21821cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, MarkChain, PruneChain>(v, c, t, route, mark_chain, prune_chain);
        });
}
} // namespace halo2::native_object_looping_sound_detach_detail
