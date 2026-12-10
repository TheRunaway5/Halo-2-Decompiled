#pragma once
// Boundary adapter for BSP cluster acoustic distance query, 253070
// (native_tu15_bsp_cluster_acoustic_distance_systems.hpp).
// ABI: EAX = cluster_a, ECX = cluster_b, EDX = StructureBsp* -> XMM0 = distance (RET 0).
// Calls 2531E0 (direct in source_sound_listener_selection, dispatched in
// source_object_loop_audio and physics_live_support).
// HALO2_REFERENCE_BSP_CLUSTER_ACOUSTIC_DISTANCE=1 restores the translated body.
// HALO2_VERIFY_BSP_CLUSTER_ACOUSTIC_DISTANCE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_bsp_cluster_acoustic_distance_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_bsp_cluster_acoustic_distance_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_bsp_cluster_acoustic_distance;
using Access = logic::bsp_cluster_acoustic_distance::Access;
using Outcome = logic::bsp_cluster_acoustic_distance::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_BSP_CLUSTER_ACOUSTIC_DISTANCE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_BSP_CLUSTER_ACOUSTIC_DISTANCE"); return v; }
enum Branch : unsigned {
    same_cluster_zero,
    packed_table_zero,
    packed_table_max,
    packed_table_interpolated,
    fallback_byte_table,
    branch_count,
};
static_assert(unsigned(Outcome::fallback_byte_table) == Branch::fallback_byte_table);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"BSP cluster acoustic distance"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }

inline constexpr std::uint32_t sites[]{
    0x253075u, 0x253087u, 0x25309fu, 0x2530aeu, 0x2530bau, 0x2530c1u,
    0x2530d4u, 0x2530e0u, 0x2530e5u, 0x2530f3u, 0x25311cu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::fallback_scale_read) + 1u);

template<class State, class EntryChild> struct Adapter : Port<State> {
    EntryChild &entry_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, EntryChild &ec)
        : Port<State>(s, c, t, {}), entry_child(ec) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    bool compare_clusters_and_zero_xmm1(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        return this->flags.zf;
    }

    void push_edi_set_bsp(std::uint32_t bsp_ptr) {
        this->push(0x25307du, this->gp[edi]);
        this->gp[edi] = bsp_ptr;
    }

    void finish_same_cluster() {
        this->s.xmm[0] = this->s.xmm[1];
        this->gp[edi] = this->pop(0x253085u);
        this->ret(0x253086u, 0u);
        this->publish(0x253086u);
    }

    bool test_positive(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    std::uint32_t order_clusters_push_ebx_esi(std::uint32_t a, std::uint32_t b) {
        auto &gp = this->gp;
        this->flags.minus(a, b, 4);
        this->push(0x253093u, gp[ebx]);
        this->push(0x253094u, gp[esi]);
        gp[esi] = b;
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            gp[esi] = a;
        }
        this->flags.minus(a, b, 4);
        if (!this->flags.zf && (this->flags.sf == this->flags.of)) {
            gp[ecx] = a;
        }
        return gp[ecx];
    }

    std::uint32_t compute_lo_tri_pre() {
        auto &gp = this->gp;
        gp[eax] = 1u + gp[esi];
        gp[eax] = this->flags.product(gp[eax], gp[esi]);
        gp[edx] = (static_cast<std::int32_t>(gp[eax]) < 0) ? 0xffffffffu : 0u;
        gp[eax] = this->flags.minus(gp[eax], gp[edx], 4);
        return gp[eax];
    }

    std::uint32_t compute_row_base(std::uint32_t cluster_cnt, std::uint32_t lo_tri_pre) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(lo_tri_pre, 1u, 4, true);
        gp[edx] = this->flags.increment(cluster_cnt, 4, true);
        gp[edx] = this->flags.product(gp[edx], gp[esi]);
        return gp[edx];
    }

    std::uint32_t compute_entry_addr(std::uint32_t row_mul, std::uint32_t data_ptr, std::uint32_t hi) {
        auto &gp = this->gp;
        gp[edx] = this->flags.minus(row_mul, gp[eax], 4);
        gp[edx] = this->flags.plus(gp[edx], data_ptr, 4);
        return 0xffffffffu + gp[edx] + hi;
    }

    bool test_byte_zero(std::uint32_t b) {
        const std::uint32_t lo = b & 0xffu;
        this->flags.logic(lo & lo, 1);
        return this->flags.zf;
    }

    void finish_packed_zero() {
        this->gp[esi] = this->pop(0x2530c9u);
        this->gp[ebx] = this->pop(0x2530cau);
        this->s.xmm[0] = this->s.xmm[1];
        this->gp[edi] = this->pop(0x2530ceu);
        this->ret(0x2530cfu, 0u);
        this->publish(0x2530cfu);
    }

    bool is_sentinel_max(std::uint32_t b) {
        this->flags.minus(b & 0xffu, logic::packed_sentinel_max, 1);
        return this->flags.zf;
    }

    void finish_packed_max() {
        this->gp[esi] = this->pop(0x2530dcu);
        this->gp[ebx] = this->pop(0x2530ddu);
        this->gp[edi] = this->pop(0x2530deu);
        this->ret(0x2530dfu, 0u);
        this->publish(0x2530dfu);
    }

    void prepare_lerp_index(std::uint32_t entry_byte) {
        auto &gp = this->gp;
        gp[eax] = entry_byte & 0xffu;
        gp[eax] = this->flags.increment(gp[eax], 4, true);
        gp[esi] = this->pop(0x2530eeu);
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(gp[eax]));
    }

    void finish_lerp(std::uint32_t, std::uint32_t, std::uint32_t p_scale) {
        auto &x = this->s.xmm;
        x[0] = ordered_mul_ss(x[0], scalar(p_scale));
        x[2] = _mm_sub_ss(x[2], x[1]);
        this->gp[ebx] = this->pop(0x2530ffu);
        x[0] = ordered_mul_ss(x[0], x[2]);
        x[0] = ordered_add_ss(x[0], x[1]);
        this->gp[edi] = this->pop(0x253108u);
        this->ret(0x253109u, 0u);
        this->publish(0x253109u);
    }

    std::uint32_t call_acoustic_entry_and_mask() {
        this->call(0x25310au, 0x25310fu, logic::acoustic_entry_target, entry_child);
        auto &gp = this->gp;
        gp[ecx] = gp[eax] & 0xffu;
        gp[ecx] = this->flags.logic(gp[ecx] & logic::fallback_byte_mask, 4);
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(gp[ecx]));
        return gp[ecx];
    }

    void finish_fallback(std::uint32_t, std::uint32_t fb_scale) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], scalar(fb_scale));
        this->gp[edi] = this->pop(0x253124u);
        this->ret(0x253125u, 0u);
        this->publish(0x253125u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case default_dist_read:
        case max_distance_read:
            this->s.xmm[0] = scalar(v);
            break;
        case packed_count_read:
        case cluster_count_read:
            gp[edx] = v;
            break;
        case packed_table_ptr_read:
            gp[ebx] = v;
            break;
        case packed_data_ptr_read:
            gp[esi] = v;
            break;
        case packed_byte_read:
            set_low_byte(gp[eax], v);
            break;
        case min_dist_field_read:
            this->s.xmm[1] = scalar(v);
            break;
        case max_dist_field_read:
            this->s.xmm[2] = scalar(v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::bsp_cluster_acoustic_distance::run(
            memory, *this, this->gp[eax], this->gp[ecx], this->gp[edx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class EntryChild>
bool bridge(State &s, Reference reference, EntryChild entry_child) {
    return run_owner(s, 0x253070u, 0x253125u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, EntryChild>(v, c, t, entry_child);
        });
}
} // namespace halo2::native_bsp_cluster_acoustic_distance_detail
