#pragma once
// Boundary adapter for populating a particle collision orientation frame, 2C4110.
#include "rendering/effects/native_tu15_effect_particle_frame_build_particle_orientation_frame_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_effect_particle_frame_build_particle_orientation_frame_detail {
using native_object_tick_detail::Trace;
inline void set_low_word(std::uint32_t &reg, std::uint32_t value) { reg = (reg & 0xffff0000u) | (value & 0xffffu); }
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_build_particle_orientation_frame;
using Access = logic::effect_particle_frame_build_particle_orientation_frame::Access;
using Outcome = logic::effect_particle_frame_build_particle_orientation_frame::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_BUILD_PARTICLE_ORIENTATION_FRAME"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_BUILD_PARTICLE_ORIENTATION_FRAME"); return v; }
enum Branch : unsigned { built, branch_count };
static_assert(unsigned(Outcome::built) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame build_particle_orientation_frame"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2c4113u, 0x2c4119u, 0x2c411bu, 0x2c411eu, 0x2c4122u, 0x2c4128u, 0x2c4130u,
    0x2c4139u, 0x2c413eu,
    0x2c4142u, 0x2c4146u, 0x2c4148u, 0x2c414bu, 0x2c414eu, 0x2c4151u,
    0x2c4154u, 0x2c4158u, 0x2c415fu, 0x2c4161u, 0x2c4165u, 0x2c4168u,
    0x2c416bu, 0x2c4170u, 0x2c4172u, 0x2c4175u, 0x2c4178u, 0x2c417bu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_vel_z_w) + 1u);

template<class State, class Child>
struct Adapter : Port<State> {
    Child &child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child &ch) : Port<State>(s, c, t, {}), child(ch) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::norm_y_r:
        case Access::local_norm_x_r:
        case Access::local_norm_z_r:
        case Access::vel_z_r: this->gp[edx] = v; break;
        case Access::norm_x_r:
        case Access::fallback_dir_r:
        case Access::pos_y_r:
        case Access::vel_y_r: this->gp[ecx] = v; break;
        case Access::material_arg_r: set_low_word(this->gp[ecx], v); break;
        case Access::norm_z_r:
        case Access::pos_x_r:
        case Access::pos_z_r:
        case Access::local_norm_y_r:
        case Access::vel_x_r: this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    void enter_frame() { this->gp[esp] = this->flags.minus(this->gp[esp], logic::kFrameSize, 4); }
    std::uint32_t normal_ptr() const { return this->gp[eax]; }
    void save_esi_and_frame_ptr() {
        this->push(0x2c4116u, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
    }
    std::uint32_t local_norm_ptr() const { return this->gp[esp] + 0x4u; }
    void set_eax_local_norm(std::uint32_t ptr) { this->gp[eax] = ptr; }
    void call_normalize() { this->call_routed(child, 0x2c4134u, 0x2c4139u, logic::kNormalizeOrFallbackTarget); }
    std::uint32_t material_arg_addr() const { return this->gp[esp] + 0x14u; }
    std::uint32_t out_frame_ptr() const { return this->gp[esi]; }
    std::uint32_t pos_ptr() const { return this->gp[ebx]; }
    void set_edx_out(std::uint32_t out) { this->gp[edx] = out; }
    std::uint32_t select_out_normal(std::uint32_t out) {
        this->gp[ecx] = out + offsetof(logic::ParticleOrientationFrame, normal);
        return this->gp[ecx];
    }
    std::uint32_t vel_ptr() const { return this->gp[edi]; }
    std::uint32_t advance_to_out_velocity() {
        this->gp[esi] = this->flags.plus(this->gp[esi], offsetof(logic::ParticleOrientationFrame, velocity), 4);
        return this->gp[esi];
    }
    void finish() {
        this->gp[esi] = this->pop(0x2c417eu);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(0x2c4182u, 4u);
        this->publish(0x2c4182u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_build_particle_orientation_frame::run(memory, *this)));
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child) {
    return run_owner(s, 0x2c4110u, 0x2c4182u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Child>(v, c, t, child); });
}
} // namespace halo2::native_effect_particle_frame_build_particle_orientation_frame_detail
