#pragma once
// Boundary adapter for deleting all particle systems linked to an effect event, 178290.
#include "rendering/effects/native_tu15_effect_particle_frame_clear_event_particle_list_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_effect_particle_frame_clear_event_particle_list_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_clear_event_particle_list;
using Access = logic::effect_particle_frame_clear_event_particle_list::Access;
using Outcome = logic::effect_particle_frame_clear_event_particle_list::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_CLEAR_EVENT_PARTICLE_LIST"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_CLEAR_EVENT_PARTICLE_LIST"); return v; }
enum Branch : unsigned { empty, cleared, branch_count };
static_assert(unsigned(Outcome::cleared) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame clear_event_particle_list"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x178290u, 0x17829du, 0x1782a3u, 0x1782b1u, 0x1782c3u, 0x1782c6u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::last_handle_w) + 1u);

template<class State, class Child>
struct Adapter : Port<State> {
    Child &child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child &ch) : Port<State>(s, c, t, {}), child(ch) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::first_handle_r: this->gp[eax] = v; break;
        case Access::table_ptr_r: this->gp[edi] = v; break;
        case Access::data_ptr_r: this->gp[edx] = v; break;
        case Access::next_handle_r: this->gp[esi] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    std::uint32_t event_ptr() const { return this->gp[ebx]; }
    std::uint32_t sentinel_value() const { return this->gp[ebp]; }
    std::uint32_t loop_table_ptr() const { return this->gp[edi]; }
    bool is_empty_list(std::uint32_t handle) {
        this->push(0x178293u, this->gp[ebp]);
        this->gp[ebp] = this->flags.logic(this->gp[ebp] | logic::kInvalidHandle, 4);
        this->flags.minus(handle, this->gp[ebp], 4);
        return this->flags.zf;
    }
    void enter_loop() {
        this->push(0x17829bu, this->gp[esi]);
        this->push(0x17829cu, this->gp[edi]);
    }
    std::uint32_t compute_system_offset(std::uint32_t handle) {
        this->gp[ecx] = handle;
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 0xffffu, 4);
        this->gp[ecx] = this->flags.product(this->gp[ecx], logic::kParticleSystemStride);
        return this->gp[ecx];
    }
    void delete_particle_system(std::uint32_t handle) {
        this->push(0x1782b5u, handle);
        this->call_routed(child, 0x1782b6u, 0x1782bbu, logic::kDeleteParticleSystemTarget);
    }
    bool continue_loop(std::uint32_t &handle) {
        this->flags.minus(this->gp[esi], this->gp[ebp], 4);
        this->gp[eax] = this->gp[esi];
        handle = this->gp[eax];
        return !this->flags.zf;
    }
    void leave_loop() {
        this->gp[edi] = this->pop(0x1782c1u);
        this->gp[esi] = this->pop(0x1782c2u);
    }
    void finish() {
        this->gp[ebp] = this->pop(0x1782c9u);
        this->ret(0x1782cau, 0u);
        this->publish(0x1782cau);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_clear_event_particle_list::run(memory, *this)));
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child) {
    return run_owner(s, 0x178290u, 0x1782cau, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Child>(v, c, t, child); });
}
} // namespace halo2::native_effect_particle_frame_clear_event_particle_list_detail
