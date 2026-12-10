#pragma once
// Boundary adapter for BSP cluster acoustic matrix entry lookup, 2531E0
// (native_tu15_bsp_cluster_acoustic_entry_systems.hpp).
// ABI: AX = cluster_a, CX = cluster_b, EDI = StructureBsp* -> AL = byte entry (RET 0).
// HALO2_REFERENCE_BSP_CLUSTER_ACOUSTIC_ENTRY=1 restores the translated body.
// HALO2_VERIFY_BSP_CLUSTER_ACOUSTIC_ENTRY=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_bsp_cluster_acoustic_entry_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_bsp_cluster_acoustic_entry_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_bsp_cluster_acoustic_entry;
using Access = logic::bsp_cluster_acoustic_entry::Access;
using Outcome = logic::bsp_cluster_acoustic_entry::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_BSP_CLUSTER_ACOUSTIC_ENTRY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_BSP_CLUSTER_ACOUSTIC_ENTRY"); return v; }
enum Branch : unsigned { same_cluster_zero, ordered_pair_lookup, swapped_pair_lookup, branch_count };
static_assert(unsigned(Outcome::swapped_pair_lookup) == Branch::swapped_pair_lookup);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"BSP cluster acoustic entry"}; return v; }

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}

inline constexpr std::uint32_t sites[]{
    0x2531fcu, 0x25320au, 0x253213u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::matrix_byte_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void prologue() {
        this->push(0x2531e0u, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
    }

    int compare_and_order_clusters() {
        auto &gp = this->gp;
        this->flags.minus(gp[eax] & 0xffffu, gp[esi] & 0xffffu, 2);
        if (this->flags.zf) return 0;
        if (this->flags.sf != this->flags.of) return -1;
        gp[ecx] = gp[eax];
        gp[eax] = gp[esi];
        gp[esi] = gp[ecx];
        return 1;
    }

    std::uint32_t compute_lo_triangle_pre() {
        auto &gp = this->gp;
        gp[ecx] = widen16(gp[eax]);
        gp[eax] = 1u + gp[ecx];
        gp[eax] = this->flags.product(gp[eax], gp[ecx]);
        gp[edx] = (static_cast<std::int32_t>(gp[eax]) < 0) ? 0xffffffffu : 0u;
        gp[eax] = this->flags.minus(gp[eax], gp[edx], 4);
        return gp[eax];
    }

    std::uint32_t compute_row_offset(std::uint32_t cluster_cnt, std::uint32_t lo_tri_pre) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(lo_tri_pre, 1u, 4, true);
        gp[edx] = this->flags.increment(cluster_cnt, 4, true);
        gp[edx] = this->flags.product(gp[edx], gp[ecx]);
        gp[edx] = this->flags.minus(gp[edx], gp[eax], 4);
        return gp[edx];
    }

    std::uint32_t compute_entry_addr(std::uint32_t row_off, std::uint32_t table_ptr) {
        auto &gp = this->gp;
        gp[edx] = this->flags.plus(row_off, table_ptr, 4);
        gp[eax] = widen16(gp[esi]);
        return 0xffffffffu + gp[edx] + gp[eax];
    }

    void finish_lookup() {
        this->gp[esi] = this->pop(0x253217u);
        this->ret(0x253218u, 0u);
        this->publish(0x253218u);
    }

    void finish_same_cluster() {
        const std::uint32_t al = this->gp[eax] & 0xffu;
        set_low_byte(this->gp[eax], this->flags.logic(al ^ al, 1));
        this->gp[esi] = this->pop(0x25321bu);
        this->ret(0x25321cu, 0u);
        this->publish(0x25321cu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == cluster_count_read) this->gp[edx] = v;
        else if (a == matrix_byte_read) set_low_byte(this->gp[eax], v);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::bsp_cluster_acoustic_entry::run(memory, *this, this->gp[edi]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x2531e0u, 0x25321cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_bsp_cluster_acoustic_entry_detail
