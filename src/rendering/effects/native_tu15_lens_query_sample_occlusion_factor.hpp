#pragma once
// Boundary adapter for lens flare occlusion factor sampling, 20D60.
#include "rendering/effects/native_tu15_lens_query_sample_occlusion_factor_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_lens_query_sample_occlusion_factor_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_lens_query_sample_occlusion_factor;
using Access = logic::lens_query_sample_occlusion_factor::Access;
using Outcome = logic::lens_query_sample_occlusion_factor::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LENS_QUERY_SAMPLE_OCCLUSION_FACTOR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LENS_QUERY_SAMPLE_OCCLUSION_FACTOR"); return v; }
enum Branch : unsigned { default_unoccluded, primary_only, combined_with_linked, branch_count };
static_assert(unsigned(Outcome::combined_with_linked) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Lens query sample occlusion factor"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x20d60u, 0x20d65u, 0x20d7eu, 0x20d82u, 0x20da7u,
    0x20dbeu, 0x20dd6u, 0x20de9u, 0x20debu, 0x20dfcu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::linked_vis_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t entry_ptr() const { return this->gp[esi]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::entry_flags_r) this->gp[eax] = v;
        else if (a == Access::entry_vis_r) this->gp[ecx] = v & 0xffu;
        else if (a == Access::arg_single_only_r) this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu);
        else if (a == Access::query_count_r || a == Access::linked_flags_r) this->gp[ecx] = v;
        else if (a == Access::linked_hdr_r) this->gp[edx] = v;
        else if (a == Access::linked_vis_r) this->gp[eax] = v & 0xffu;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool test_flag_bit1(std::uint32_t flags) {
        this->flags.logic((flags & 0xffu) & 2u, 1);
        return !this->flags.zf;
    }
    void init_one(std::uint32_t one) {
        this->s.xmm[3] = from_bits(one);
        this->s.xmm[0] = this->s.xmm[3];
    }
    bool test_flag_bit0(std::uint32_t flags) {
        this->flags.logic((flags & 0xffu) & 1u, 1);
        return !this->flags.zf;
    }
    void scale_and_clamp_primary(std::uint8_t vis, std::uint32_t recip) {
        this->s.xmm[4] = from_bits(recip);
        this->s.xmm[2] = _mm_xor_ps(this->s.xmm[2], this->s.xmm[2]);
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(vis));
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[4]);
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[0], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[0] = this->s.xmm[2];
        } else {
            this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[3], false);
            if (!this->flags.cf && !this->flags.zf) this->s.xmm[0] = this->s.xmm[3];
        }
    }
    bool is_nonzero_u8(std::uint8_t v) {
        this->flags.logic(v & v, 1);
        return !this->flags.zf;
    }
    std::uint32_t extract_link_index(std::uint32_t flags) {
        this->gp[eax] = this->flags.right(flags, 7u, 4, false);
        this->gp[eax] = this->flags.logic(this->gp[eax] & 0x1ffu, 4);
        this->flags.minus(this->gp[eax], 0x1ffu, 4);
        return this->gp[eax];
    }
    bool link_in_range(std::uint32_t idx, std::uint32_t count) {
        this->gp[ecx] = this->flags.increment(count, 4, true);
        this->flags.minus(idx, this->gp[ecx], 4);
        if (this->flags.cf || this->flags.zf) this->gp[ecx] = idx;
        this->flags.minus(this->gp[ecx], idx, 4);
        return this->flags.zf;
    }
    std::uint32_t compute_linked_entry(std::uint32_t idx) {
        this->gp[eax] = this->flags.shift(idx, 5u, 4);
        this->gp[eax] = this->flags.plus(this->gp[eax], logic::kQueryTableBaseAddr, 4);
        return this->gp[eax];
    }
    bool linked_is_root(std::uint32_t lflags) {
        this->gp[edx] = this->flags.logic(lflags & 0xff80u, 4);
        this->flags.minus(this->gp[edx], 0xff80u, 4);
        return this->flags.zf;
    }
    bool same_player_group(std::uint32_t lhdr, std::uint32_t ehdr) {
        this->gp[edx] = this->flags.logic(lhdr ^ ehdr, 4);
        this->flags.logic((this->gp[edx] & 0xffu) & 6u, 1);
        return this->flags.zf;
    }
    bool test_linked_bits(std::uint32_t lflags) {
        this->flags.logic((lflags & 0xffu) & 2u, 1);
        if (this->flags.zf) return false;
        this->flags.logic((lflags & 0xffu) & 1u, 1);
        return !this->flags.zf;
    }
    void combine_linked_and_return(std::uint8_t lvis) {
        this->s.xmm[1] = _mm_cvtsi32_ss(this->s.xmm[1], static_cast<std::int32_t>(lvis));
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[4]);
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[1], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[1] = ordered_mul_ss(this->s.xmm[2], this->s.xmm[0]);
            this->s.xmm[0] = this->s.xmm[1];
            this->ret(0x20e17u, 4u);
            this->publish(0x20e17u);
            return;
        }
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[3], false);
        if (!this->flags.cf && !this->flags.zf) this->s.xmm[1] = this->s.xmm[3];
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[0] = this->s.xmm[1];
        this->ret(0x20e29u, 4u);
        this->publish(0x20e29u);
    }
    void finish_ret() {
        this->ret(0x20e29u, 4u);
        this->publish(0x20e29u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::lens_query_sample_occlusion_factor::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x20d60u, 0x20e29u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_lens_query_sample_occlusion_factor_detail
