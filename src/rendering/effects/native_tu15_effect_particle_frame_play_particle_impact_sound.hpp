#pragma once
// Boundary adapter for emitting a collision sound from a particle impact, 250310.
#include "rendering/effects/native_tu15_effect_particle_frame_play_particle_impact_sound_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_effect_particle_frame_play_particle_impact_sound_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_play_particle_impact_sound;
using Access = logic::effect_particle_frame_play_particle_impact_sound::Access;
using Outcome = logic::effect_particle_frame_play_particle_impact_sound::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_PLAY_PARTICLE_IMPACT_SOUND"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_PLAY_PARTICLE_IMPACT_SOUND"); return v; }
enum Branch : unsigned { played, branch_count };
static_assert(unsigned(Outcome::played) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame play_particle_impact_sound"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x250316u, 0x250318u, 0x25031bu, 0x25031eu,
    0x250322u, 0x250328u, 0x25032cu,
    0x250335u, 0x25033bu, 0x25033du, 0x250341u, 0x250344u, 0x250347u, 0x250353u, 0x250357u,
    0x250367u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::sound_tag_r) + 1u);

template<class State, class Child>
struct Adapter : Port<State> {
    Child &child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child &ch) : Port<State>(s, c, t, {}), child(ch) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::pos_x_r: this->gp[ecx] = v; break;
        case Access::pos_y_r: this->gp[edx] = v; break;
        case Access::pos_z_r:
        case Access::default_forward_r:
        case Access::vel_y_r: this->gp[eax] = v; break;
        case Access::default_vel_ptr_r:
        case Access::vel_z_r: this->gp[ecx] = v; break;
        case Access::vel_x_r:
        case Access::sound_tag_r: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    std::uint32_t enter() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::kFrameSize, 4);
        this->gp[eax] = this->gp[edi] + offsetof(logic::ParticleDatum, pos_x);
        return this->gp[eax];
    }
    std::uint32_t esp_pre_push() const { return this->gp[esp]; }
    std::uint32_t push_esi_and_params_base() {
        this->push(0x250327u, this->gp[esi]);
        return this->gp[esp] + 0x4u;
    }
    std::uint32_t params_base() const { return this->gp[esp] + 0x4u; }
    std::uint32_t call_encode_normal() {
        this->call_routed(child, 0x250330u, 0x250335u, logic::kEncodeNormalTarget);
        return this->gp[eax];
    }
    void prepare_locate_cluster(std::uint32_t pbase) {
        this->gp[edx] = pbase;
        this->gp[esi] = pbase + offsetof(logic::SoundEmitParams, location_words);
    }
    void call_locate_cluster() {
        this->call_routed(child, 0x25035bu, 0x250360u, logic::kLocateClusterTarget);
    }
    void call_compute_speed() {
        this->gp[eax] = this->gp[edi];
        this->call_routed(child, 0x250362u, 0x250367u, logic::kComputeSpeedTarget);
    }
    std::uint32_t sound_tag_addr() const { return this->gp[esp] + 0x2cu; }
    void call_play_sound(std::uint32_t tag) {
        this->push(0x25036bu, tag);
        this->gp[edx] = this->gp[esp] + 0x8u;
        this->call_routed(child, 0x250370u, 0x250375u, logic::kPlaySoundTarget);
    }
    void finish() {
        this->gp[esi] = this->pop(0x250375u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(0x250379u, 4u);
        this->publish(0x250379u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_play_particle_impact_sound::run(memory, *this)));
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child) {
    return run_owner(s, 0x250310u, 0x250379u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Child>(v, c, t, child); });
}
} // namespace halo2::native_effect_particle_frame_play_particle_impact_sound_detail
