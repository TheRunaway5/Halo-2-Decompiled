#pragma once
// Boundary adapter for blending or halving an effect event packed RGB color, 178920.
#include "rendering/effects/native_tu15_effect_particle_frame_blend_event_color_channel_systems.hpp"
#include "gameplay/units/native_tu15_observed_effect_owner.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include <bit>

namespace halo2::native_effect_particle_frame_blend_event_color_channel_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_observed_effect::EffectPort;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_effect_particle_frame_blend_event_color_channel;
using Access = logic::effect_particle_frame_blend_event_color_channel::Access;
using Outcome = logic::effect_particle_frame_blend_event_color_channel::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_BLEND_EVENT_COLOR_CHANNEL"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_BLEND_EVENT_COLOR_CHANNEL"); return v; }
enum Branch : unsigned { mode0_skip, mode0_scale_half, mode1_direct_copy, mode1_multiply, branch_count };
static_assert(unsigned(Outcome::mode1_multiply) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame blend_event_color_channel"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x178920u,
    0x178939u, 0x178941u, 0x17894au, 0x17894fu, 0x178959u, 0x17895fu, 0x17896cu, 0x17897au,
    0x17899au, 0x17899fu, 0x1789a5u, 0x1789aau, 0x1789b0u, 0x1789b6u, 0x1789bcu, 0x1789c2u, 0x1789ccu, 0x1789dau,
    0x1789e3u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::m1_copy_color_w) + 1u);

template<class State, class Child>
struct Adapter : EffectPort<State> {
    Child &child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child &ch) : EffectPort<State>(s, c, t, {}), child(ch) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::mode_arg_r) set_low_byte(this->gp[edx], v);
        // MOVSS has already replaced all lanes if MULSS's memory read fails.
        if (a == Access::m1_a_r_r || a == Access::m1_a_g_r || a == Access::m1_a_b_r)
            this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(v));
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    std::uint32_t mode_arg_addr() const { return this->gp[esp] + 0x4u; }
    std::uint32_t current_esp() const { return this->gp[esp]; }
    std::uint32_t event_ptr() const { return this->gp[esi]; }
    std::uint32_t default_color() const { return this->gp[ecx]; }
    void alloc_frame() { this->gp[esp] = this->flags.minus(this->gp[esp], logic::kFrameSize, 4); }
    bool is_mode_zero(std::uint8_t mode) {
        this->flags.logic(mode & mode, 1);
        return this->flags.zf;
    }
    bool has_color_flag() {
        const std::uint32_t al = this->gp[eax] & 0xffu;
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    void call_unpack_secondary() {
        this->gp[eax] = this->gp[esp];
        this->gp[ecx] = this->gp[edi];
        this->call_routed(child, 0x178934u, 0x178939u, logic::kUnpackRgbTarget);
    }
    void sse_set_half(std::uint32_t bits) { this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(bits)); }
    std::uint32_t sse_mul_half(std::uint32_t bits) {
        this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(bits));
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1]));
    }
    std::uint32_t sse_mul_half_and_push_buf(std::uint32_t bits) {
        this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(bits));
        this->gp[ecx] = this->gp[eax];
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        this->push(0x17896bu, this->gp[ecx]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1]));
    }
    std::uint32_t call_pack_m0() {
        this->call_routed(child, 0x178972u, 0x178977u, logic::kPackRgbTarget);
        this->gp[esp] = this->flags.plus(this->gp[esp], 4u, 4);
        return this->gp[eax];
    }
    void finish_mode0() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(0x178980u, 4u);
        this->publish(0x178980u);
    }
    void call_unpack_pair() {
        this->gp[eax] = this->gp[esp];
        this->call_routed(child, 0x17898au, 0x17898fu, logic::kUnpackRgbTarget);
        this->gp[eax] = this->gp[esp] + 0xcu;
        this->gp[ecx] = this->gp[edi];
        this->call_routed(child, 0x178995u, 0x17899au, logic::kUnpackRgbTarget);
    }
    std::uint32_t sse_mul_pair(std::uint32_t, std::uint32_t b) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(b)));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }
    std::uint32_t sse_mul_pair_and_push_buf(std::uint32_t a, std::uint32_t b) {
        const auto product = sse_mul_pair(a, b);
        this->gp[eax] = this->gp[esp];
        this->push(0x1789cbu, this->gp[eax]);
        return product;
    }
    std::uint32_t call_pack_m1() {
        this->call_routed(child, 0x1789d2u, 0x1789d7u, logic::kPackRgbTarget);
        this->gp[esp] = this->flags.plus(this->gp[esp], 4u, 4);
        return this->gp[eax];
    }
    void finish_mode1_mul() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(0x1789e0u, 4u);
        this->publish(0x1789e0u);
    }
    void finish_mode1_copy() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(0x1789e9u, 4u);
        this->publish(0x1789e9u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_blend_event_color_channel::run(memory, *this)));
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child, bool resumable = false) {
    return native_observed_effect::run(s, resumable, 0x178920u, 0x1789e9u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Child>(v, c, t, child); });
}
} // namespace halo2::native_effect_particle_frame_blend_event_color_channel_detail
