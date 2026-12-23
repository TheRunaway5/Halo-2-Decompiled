#pragma once
// Boundary adapter for emitting a decal on particle collision, 250380.
#include "rendering/effects/native_tu15_effect_particle_frame_emit_particle_collision_decal_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_effect_particle_frame_emit_particle_collision_decal_detail {
using native_object_tick_detail::Trace;
inline void set_low_word(std::uint32_t &reg, std::uint32_t value) { reg = (reg & 0xffff0000u) | (value & 0xffffu); }
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_emit_particle_collision_decal;
using Access = logic::effect_particle_frame_emit_particle_collision_decal::Access;
using Outcome = logic::effect_particle_frame_emit_particle_collision_decal::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_EMIT_PARTICLE_COLLISION_DECAL"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_EMIT_PARTICLE_COLLISION_DECAL"); return v; }
enum Branch : unsigned { no_hit_info, emitted, branch_count };
static_assert(unsigned(Outcome::emitted) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame emit_particle_collision_decal"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x250395u, 0x25039eu, 0x2503a2u, 0x2503aeu, 0x2503b2u, 0x2503bfu, 0x2503cdu, 0x2503d3u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg1_r) + 1u);

template<class State, class Child>
struct Adapter : Port<State> {
    Child &child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child &ch) : Port<State>(s, c, t, {}), child(ch) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::arg0_r:
        case Access::vtable_ptr_r:
        case Access::arg1_r: this->gp[edx] = v; break;
        case Access::surface_index_r: set_low_word(this->gp[eax], v); break;
        case Access::packed_surface_arg_r: this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    void enter_and_locate() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::kFrameSize, 4);
        this->push(0x250383u, this->gp[esi]);
        this->gp[edx] = this->gp[ebx] + offsetof(logic::ParticleDatum, pos_x);
        this->gp[esi] = this->gp[esp] + 0x4u;
        this->call_routed(child, 0x25038bu, 0x250390u, logic::kLocateClusterTarget);
    }
    bool hit_info_is_null() {
        this->flags.logic(this->gp[edi] & this->gp[edi], 4);
        this->gp[esi] = this->pop(0x250392u);
        return this->flags.zf;
    }
    std::uint32_t arg0_addr() const { return this->gp[esp] + 0xcu; }
    std::uint32_t hit_info_ptr() const { return this->gp[edi]; }
    std::uint32_t call_resolve_interface() {
        this->call_routed(child, 0x250399u, 0x25039eu, logic::kResolveInterfaceTarget);
        return this->gp[eax];
    }
    void set_this_ptr(std::uint32_t iface) { this->gp[ecx] = iface; }
    void call_vtable_query(std::uint32_t target) {
        this->call_routed(child, 0x2503a2u, 0x2503a5u, target);
    }
    std::uint32_t compute_mode_from_flag() {
        set_low_byte(this->gp[eax], this->flags.minus(0u, this->gp[eax] & 0xffu, 1));
        this->gp[eax] = this->flags.borrow(this->gp[eax], this->gp[eax], 4);
        this->gp[eax] = this->flags.minus(0u, this->gp[eax], 4);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        this->gp[edx] = this->gp[eax];
        return this->gp[edx];
    }
    std::uint32_t call_compute_speed() {
        this->gp[eax] = this->gp[ebx];
        this->call_routed(child, 0x2503b9u, 0x2503beu, logic::kComputeSpeedTarget);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }
    std::uint32_t push_speed_slot() {
        this->push(0x2503beu, this->gp[ecx]);
        return this->gp[esp];
    }
    void push_location_and_normal() {
        this->gp[ecx] = this->gp[esp] + 0x4u;
        this->push(0x2503c8u, this->gp[ecx]);
        this->gp[eax] = this->gp[edi] + offsetof(logic::CollisionInfo, normal_x);
        this->push(0x2503ccu, this->gp[eax]);
    }
    std::uint32_t packed_surface_arg_addr() const { return this->gp[esp] + 0x18u; }
    void push_surface_and_mode(std::uint32_t packed_surf, std::uint32_t) {
        this->push(0x2503d1u, packed_surf);
        this->push(0x2503d2u, this->gp[edx]);
    }
    std::uint32_t arg1_addr() const { return this->gp[esp] + 0x24u; }
    void call_emit_decal(std::uint32_t arg1) {
        this->push(0x2503d7u, logic::kDecalLayerTag);
        this->push(0x2503d9u, logic::kInvalidHandle);
        this->gp[ecx] = this->gp[edi] + offsetof(logic::CollisionInfo, velocity_x);
        this->push(0x2503deu, arg1);
        this->gp[eax] = this->gp[edi];
        this->call_routed(child, 0x2503e1u, 0x2503e6u, logic::kEmitDecalTarget);
    }
    void finish() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(0x2503e9u, 8u);
        this->publish(0x2503e9u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_emit_particle_collision_decal::run(memory, *this)));
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child) {
    return run_owner(s, 0x250380u, 0x2503e9u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Child>(v, c, t, child); });
}
} // namespace halo2::native_effect_particle_frame_emit_particle_collision_decal_detail
