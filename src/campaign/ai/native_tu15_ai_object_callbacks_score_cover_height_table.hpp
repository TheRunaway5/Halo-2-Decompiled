#pragma once
// Boundary adapter for AI cover height jump-table scoring callback, 269B60.
#include "campaign/ai/native_tu15_ai_object_callbacks_score_cover_height_table_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_ai_object_callbacks_score_cover_height_table_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_sum_ss;
namespace logic = halo2::native_ai_object_callbacks_score_cover_height_table;
using Access = logic::ai_object_callbacks_score_cover_height_table::Access;
using Outcome = logic::ai_object_callbacks_score_cover_height_table::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_SCORE_COVER_HEIGHT_TABLE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_SCORE_COVER_HEIGHT_TABLE"); return v; }
enum Branch : unsigned { inactive_ctx, null_pos_bonus, table_scored, branch_count };
static_assert(unsigned(Outcome::table_scored) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks score cover height table"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x269b60u, 0x269b64u, 0x269b6cu, 0x269b76u, 0x269b7eu, 0x269b86u,
    0x269b93u, 0x269b9fu, 0x269ba6u, 0x269bb0u, 0x269bb8u, 0x269bc1u, 0x269bcfu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::pos_act_ret_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_ctx_r) this->gp[ecx] = v;
        else if (a == Access::ctx_flag618_r || a == Access::pos_act_ret_r) this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu);
        else if (a == Access::arg_pos_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool is_nz_al(std::uint8_t v) { this->flags.logic(v & v, 1); return !this->flags.zf; }
    bool is_nz_eax(std::uint32_t v) { this->flags.logic(v & v, 4); return !this->flags.zf; }
    std::uint32_t add_f32_xmm0(std::uint32_t a, std::uint32_t b) {
        this->s.xmm[0] = ordered_sum_ss(from_bits(a), from_bits(b));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }
    std::uint32_t sign_extend_cmp4_zero_xmm0(std::uint16_t ht) {
        this->gp[ecx] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(ht)));
        this->flags.minus(this->gp[ecx], 4u, 4);
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        return this->gp[ecx];
    }
    bool flags_le4() const { return this->flags.cf || this->flags.zf; }
    std::uint32_t canonical_branch_target(std::uint32_t p) {
        if (this->s.image == halo2::SourcePhysicsContactImage::MapPack11) return p;
        switch (p) {
        case 0x269ab1u: case 0x269abbu: case 0x269ac5u: case 0x269adfu:
        case 0x269ae9u: case 0x269af3u: case 0x269afdu: case 0x269b05u:
        case 0x269ba6u: case 0x269bb0u: case 0x269bb8u:
            return p;
        default:
            throw std::runtime_error("Unbound TU1.5 contact dispatch target");
        }
    }
    [[noreturn]] void throw_invalid_branch() {
        throw std::runtime_error("Required original solver dispatch target unavailable");
    }
    void set_xmm0(std::uint32_t v) { this->s.xmm[0] = from_bits(v); }
    std::uint32_t add_xmm0_to_xmm1(std::uint32_t sc) {
        this->s.xmm[1] = ordered_sum_ss(from_bits(sc), this->s.xmm[0]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1]));
    }
    void finish_ret_one_early() {
        this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u;
        this->ret(0x269b90u, 12u);
        this->publish(0x269b90u);
    }
    void finish_ret_one() {
        this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u;
        this->ret(0x269bccu, 12u);
        this->publish(0x269bccu);
    }
    void finish_ret_pos() {
        this->ret(0x269bd2u, 12u);
        this->publish(0x269bd2u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_score_cover_height_table::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x269b60u, 0x269bd2u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ai_object_callbacks_score_cover_height_table_detail
